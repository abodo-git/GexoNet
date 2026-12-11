#include "win/firewall.h"

#ifdef _WIN32

#include <windows.h>
#include <comdef.h>  // _bstr_t, for the BSTR parameters the firewall API takes
#include <netfw.h>
#include <objbase.h>

#include <cstdio>
#include <vector>

namespace gx {

namespace {

constexpr wchar_t kGroup[] = L"GexoNet";

std::wstring WideFromUtf8(const std::string& text) {
  if (text.empty()) return std::wstring();
  const int need = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  if (need <= 1) return std::wstring();
  std::wstring out(static_cast<size_t>(need - 1), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), need);
  return out;
}

std::string Utf8FromWide(const wchar_t* text) {
  if (!text || !*text) return std::string();
  const int need = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
  if (need <= 1) return std::string();
  std::string out(static_cast<size_t>(need - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), need, nullptr, nullptr);
  return out;
}

std::wstring RuleName(int64_t app_id, bool outbound) {
  wchar_t buffer[128];
  std::swprintf(buffer, 128, L"GexoNet|%lld|%s", static_cast<long long>(app_id),
                outbound ? L"out" : L"in");
  return std::wstring(buffer);
}

class ComRule {
 public:
  ComRule() = default;
  ~ComRule() {
    if (rule_) rule_->Release();
  }
  INetFwRule* get() { return rule_; }
  bool create() {
    if (rule_) return true;
    return SUCCEEDED(CoCreateInstance(__uuidof(NetFwRule), nullptr, CLSCTX_INPROC_SERVER,
                                      __uuidof(INetFwRule), reinterpret_cast<void**>(&rule_)));
  }

 private:
  INetFwRule* rule_ = nullptr;
};

class ComPolicy {
 public:
  ComPolicy() = default;
  ~ComPolicy() {
    if (rules_) rules_->Release();
    if (policy_) policy_->Release();
  }
  bool open() {
    if (rules_) return true;
    if (FAILED(CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER,
                                __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&policy_)))) {
      return false;
    }
    return SUCCEEDED(policy_->get_Rules(&rules_));
  }
  INetFwRules* rules() { return rules_; }
  INetFwPolicy2* policy() { return policy_; }

 private:
  INetFwPolicy2* policy_ = nullptr;
  INetFwRules* rules_ = nullptr;
};

}  // namespace

bool FirewallAvailable() { return true; }

bool ApplyFirewallRule(const FirewallRuleSpec& spec, std::string* error) {
  if (spec.program_path.empty()) {
    if (error) *error = "a firewall rule needs a program path";
    return false;
  }
  ComPolicy policy;
  if (!policy.open()) {
    if (error) *error = "the Windows Firewall API is not reachable (administrator rights?)";
    return false;
  }

  const std::wstring name = RuleName(spec.app_id, spec.outbound);
  INetFwRule* existing = nullptr;
  if (FAILED(policy.rules()->Item(_bstr_t(name.c_str()), &existing))) {
    ComRule fresh;
    if (!fresh.create()) {
      if (error) *error = "could not create a firewall rule object";
      return false;
    }
    existing = fresh.get();
    existing->AddRef();
  }

  const std::wstring program = WideFromUtf8(spec.program_path);
  /* Name the property that failed: a bare HRESULT in a log is not a diagnosis. */
  const char* step = "name";
  HRESULT hr = existing->put_Name(_bstr_t(name.c_str()));
  if (SUCCEEDED(hr)) {
    step = "grouping";
    hr = existing->put_Grouping(_bstr_t(kGroup));
  }
  if (SUCCEEDED(hr)) {
    step = "application";
    hr = existing->put_ApplicationName(_bstr_t(program.c_str()));
  }
  if (SUCCEEDED(hr)) {
    step = "protocol";
    hr = existing->put_Protocol(NET_FW_IP_PROTOCOL_ANY);
  }
  if (SUCCEEDED(hr)) {
    step = "direction";
    hr = existing->put_Direction(spec.outbound ? NET_FW_RULE_DIR_OUT : NET_FW_RULE_DIR_IN);
  }
  if (SUCCEEDED(hr)) {
    step = "action";
    hr = existing->put_Action(spec.block ? NET_FW_ACTION_BLOCK : NET_FW_ACTION_ALLOW);
  }
  if (SUCCEEDED(hr)) {
    step = "profiles";
    /* Rules take a bitmask of the three real profiles. NET_FW_PROFILE2_ALL is
     * 0x7FFFFFFF and the rule object rejects it, and an unset mask is rejected
     * too, so the three bits are set explicitly. */
    hr = existing->put_Profiles(NET_FW_PROFILE2_DOMAIN | NET_FW_PROFILE2_PRIVATE |
                                NET_FW_PROFILE2_PUBLIC);
  }
  if (SUCCEEDED(hr)) {
    step = "enabled";
    hr = existing->put_Enabled(VARIANT_TRUE);
  }
  if (SUCCEEDED(hr)) {
    step = "add";
    hr = policy.rules()->Add(existing);
  }
  existing->Release();

  if (FAILED(hr)) {
    if (error) {
      char buffer[192];
      std::snprintf(buffer, sizeof(buffer),
                    "Windows Firewall refused the rule at %s (0x%08lX)", step,
                    static_cast<unsigned long>(hr));
      *error = buffer;
    }
    return false;
  }

  /* Read the rule back: the app never reports a rule it cannot see. */
  INetFwRule* written = nullptr;
  if (FAILED(policy.rules()->Item(_bstr_t(name.c_str()), &written)) || !written) {
    if (error) *error = "the firewall accepted the rule but does not list it back";
    return false;
  }
  written->Release();
  return true;
}

bool RemoveFirewallRule(int64_t app_id, bool outbound, std::string* error) {
  ComPolicy policy;
  if (!policy.open()) {
    if (error) *error = "the Windows Firewall API is not reachable";
    return false;
  }
  const std::wstring name = RuleName(app_id, outbound);
  const HRESULT hr = policy.rules()->Remove(_bstr_t(name.c_str()));
  if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
    if (error) *error = "Windows Firewall refused to remove the rule";
    return false;
  }

  /* Ask the firewall whether it is really gone instead of trusting the call. */
  INetFwRule* leftover = nullptr;
  const HRESULT still_there = policy.rules()->Item(_bstr_t(name.c_str()), &leftover);
  if (SUCCEEDED(still_there) && leftover) {
    leftover->Release();
    if (error) *error = "the rule is still present after removal";
    return false;
  }
  return true;
}

std::vector<std::string> ListGexoNetRules(std::string* error) {
  std::vector<std::string> out;
  ComPolicy policy;
  if (!policy.open()) {
    if (error) *error = "the Windows Firewall API is not reachable";
    return out;
  }
  IUnknown* unknown = nullptr;
  if (FAILED(policy.rules()->get__NewEnum(&unknown)) || !unknown) {
    if (error) *error = "could not enumerate the firewall rules";
    return out;
  }
  IEnumVARIANT* enumerator = nullptr;
  if (FAILED(unknown->QueryInterface(__uuidof(IEnumVARIANT), reinterpret_cast<void**>(&enumerator)))) {
    unknown->Release();
    if (error) *error = "could not enumerate the firewall rules";
    return out;
  }
  VARIANT item;
  VariantInit(&item);
  ULONG fetched = 0;
  while (enumerator->Next(1, &item, &fetched) == S_OK && fetched == 1) {
    if (item.vt == VT_DISPATCH && item.pdispVal) {
      INetFwRule* rule = nullptr;
      if (SUCCEEDED(item.pdispVal->QueryInterface(__uuidof(INetFwRule),
                                                  reinterpret_cast<void**>(&rule)))) {
        BSTR group = nullptr;
        BSTR name = nullptr;
        BSTR program = nullptr;
        if (SUCCEEDED(rule->get_Grouping(&group)) && group &&
            std::wstring(group).find(kGroup) == 0) {
          rule->get_Name(&name);
          rule->get_ApplicationName(&program);
          out.push_back(Utf8FromWide(name) + " -> " + Utf8FromWide(program));
        }
        if (group) SysFreeString(group);
        if (name) SysFreeString(name);
        if (program) SysFreeString(program);
        rule->Release();
      }
    }
    VariantClear(&item);
  }
  enumerator->Release();
  unknown->Release();
  return out;
}

bool RemoveAllGexoNetRules(std::string* error) {
  ComPolicy policy;
  if (!policy.open()) {
    if (error) *error = "the Windows Firewall API is not reachable";
    return false;
  }
  IUnknown* unknown = nullptr;
  if (FAILED(policy.rules()->get__NewEnum(&unknown)) || !unknown) {
    if (error) *error = "could not enumerate the firewall rules";
    return false;
  }
  IEnumVARIANT* enumerator = nullptr;
  if (FAILED(unknown->QueryInterface(__uuidof(IEnumVARIANT), reinterpret_cast<void**>(&enumerator)))) {
    unknown->Release();
    if (error) *error = "could not enumerate the firewall rules";
    return false;
  }

  std::vector<std::wstring> doomed;
  VARIANT item;
  VariantInit(&item);
  ULONG fetched = 0;
  while (enumerator->Next(1, &item, &fetched) == S_OK && fetched == 1) {
    if (item.vt == VT_DISPATCH && item.pdispVal) {
      INetFwRule* rule = nullptr;
      if (SUCCEEDED(item.pdispVal->QueryInterface(__uuidof(INetFwRule),
                                                  reinterpret_cast<void**>(&rule)))) {
        BSTR group = nullptr;
        BSTR name = nullptr;
        if (SUCCEEDED(rule->get_Grouping(&group)) && group &&
            std::wstring(group).find(kGroup) == 0) {
          if (SUCCEEDED(rule->get_Name(&name)) && name) doomed.emplace_back(name);
        }
        if (group) SysFreeString(group);
        if (name) SysFreeString(name);
        rule->Release();
      }
    }
    VariantClear(&item);
  }
  enumerator->Release();
  unknown->Release();

  for (const std::wstring& name : doomed) {
    policy.rules()->Remove(_bstr_t(name.c_str()));
  }
  return true;
}

}  // namespace gx

#else

namespace gx {

bool FirewallAvailable() { return false; }

std::vector<std::string> ListGexoNetRules(std::string* error) {
  if (error) *error = "Windows Firewall is Windows only";
  return {};
}

bool ApplyFirewallRule(const FirewallRuleSpec&, std::string* error) {
  if (error) *error = "Windows Firewall is Windows only";
  return false;
}

bool RemoveFirewallRule(int64_t, bool, std::string* error) {
  if (error) *error = "Windows Firewall is Windows only";
  return false;
}

bool RemoveAllGexoNetRules(std::string* error) {
  if (error) *error = "Windows Firewall is Windows only";
  return false;
}

}  // namespace gx

#endif
