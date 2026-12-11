#include "win/firewall.h"

#ifdef _WIN32

#include <windows.h>
#include <comdef.h>  // _bstr_t, for the BSTR parameters the firewall API takes
#include <netfw.h>
#include <objbase.h>

#include <cstdio>
#include <cstring>
#include <string>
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

/* Windows refuses a rule name containing "|" with "the name contains invalid
 * characters", which is what produced E_INVALIDARG from Rules::Add and an
 * unreadable exit code from netsh. Hyphens are accepted by both. */
std::wstring RuleName(int64_t app_id, bool outbound) {
  wchar_t buffer[128];
  std::swprintf(buffer, 128, L"GexoNet-%lld-%s", static_cast<long long>(app_id),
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

std::string FirstLine(const std::string& text) {
  const size_t end = text.find('\n');
  std::string line = end == std::string::npos ? text : text.substr(0, end);
  while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
  return line;
}

/* Runs netsh with these arguments and returns what it printed. netsh is used to
 * write and delete the rule because the COM rule collection refuses Add with
 * E_INVALIDARG on this Windows build; the read-back below still goes through the
 * firewall API, so the app only reports a rule it can actually see. */
bool RunNetsh(const std::wstring& arguments, std::string* output, std::string* why) {
  wchar_t system_root[MAX_PATH] = {0};
  const UINT root_len = GetSystemDirectoryW(system_root, MAX_PATH);
  const std::wstring netsh = root_len > 0
                                 ? std::wstring(system_root, root_len) + L"\\netsh.exe"
                                 : std::wstring(L"netsh.exe");
  const std::wstring command = L"\"" + netsh + L"\" " + arguments;

  /* netsh's console output does not survive a pipe here, so it writes to a file
   * we hand it, and the file is what the error message quotes. */
  wchar_t temp_dir[MAX_PATH] = {0};
  if (GetTempPathW(MAX_PATH, temp_dir) == 0) {
    if (why) *why = "no temporary folder for the netsh log";
    return false;
  }
  const std::wstring log_path = std::wstring(temp_dir) + L"gexonet-netsh.txt";
  SECURITY_ATTRIBUTES inheritable = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
  HANDLE log = CreateFileW(log_path.c_str(), GENERIC_WRITE | GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
  if (log == INVALID_HANDLE_VALUE) {
    if (why) *why = "could not open a log for netsh";
    return false;
  }

  STARTUPINFOW startup;
  std::memset(&startup, 0, sizeof(startup));
  startup.cb = sizeof(startup);
  startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
  startup.wShowWindow = SW_HIDE;
  startup.hStdOutput = log;
  startup.hStdError = log;

  PROCESS_INFORMATION process;
  std::memset(&process, 0, sizeof(process));
  std::vector<wchar_t> mutable_command(command.begin(), command.end());
  mutable_command.push_back(L'\0');
  const BOOL started = CreateProcessW(nullptr, mutable_command.data(), nullptr, nullptr, TRUE,
                                      CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
  if (!started) {
    if (why) *why = "could not start netsh (error " + std::to_string(GetLastError()) + ")";
    CloseHandle(log);
    return false;
  }
  WaitForSingleObject(process.hProcess, 30000);
  DWORD code = 1;
  GetExitCodeProcess(process.hProcess, &code);
  CloseHandle(process.hProcess);
  CloseHandle(process.hThread);

  LARGE_INTEGER zero;
  zero.QuadPart = 0;
  SetFilePointerEx(log, zero, nullptr, FILE_BEGIN);
  char chunk[512];
  DWORD read = 0;
  while (ReadFile(log, chunk, sizeof(chunk), &read, nullptr) && read > 0) {
    if (output) output->append(chunk, read);
  }
  CloseHandle(log);
  DeleteFileW(log_path.c_str());

  if (code != 0 && why) {
    *why = "netsh exited " + std::to_string(static_cast<unsigned long>(code)) +
           (output && !output->empty() ? ": " + FirstLine(*output) : " with no output");
  }
  return code == 0;
}

}  // namespace

bool FirewallAvailable() { return true; }

bool ApplyFirewallRule(const FirewallRuleSpec& spec, std::string* error) {
  if (spec.program_path.empty()) {
    if (error) *error = "a firewall rule needs a program path";
    return false;
  }
  const std::wstring name = RuleName(spec.app_id, spec.outbound);
  const std::wstring program = WideFromUtf8(spec.program_path);

  std::wstring arguments = L"advfirewall firewall add rule name=\"" + name + L"\" dir=";
  arguments += spec.outbound ? L"out" : L"in";
  arguments += L" action=";
  arguments += spec.block ? L"block" : L"allow";
  arguments += L" program=\"" + program + L"\" enable=yes profile=any";
  std::string output;
  std::string why;
  if (!RunNetsh(arguments, &output, &why)) {
    if (error) *error = "could not write the rule: " + why;
    return false;
  }

  /* Read the rule back from the firewall: the app never reports a rule it cannot see. */
  ComPolicy policy;
  if (!policy.open()) {
    if (error) *error = "the rule was written but the firewall cannot be read back";
    return false;
  }
  INetFwRule* written = nullptr;
  if (FAILED(policy.rules()->Item(_bstr_t(name.c_str()), &written)) || !written) {
    if (error) *error = "the firewall accepted the rule but does not list it back";
    return false;
  }
  /* netsh cannot set a group, so it is set here: that is what lets the app find
   * every rule it owns in one pass. */
  BSTR current_group = nullptr;
  const bool grouped = SUCCEEDED(written->get_Grouping(&current_group)) && current_group &&
                       std::wstring(current_group) == kGroup;
  if (current_group) SysFreeString(current_group);
  if (!grouped) written->put_Grouping(_bstr_t(kGroup));
  written->Release();
  return true;
}

bool RemoveFirewallRule(int64_t app_id, bool outbound, std::string* error) {
  const std::wstring name = RuleName(app_id, outbound);
  std::string output;
  std::string why;
  RunNetsh(L"advfirewall firewall delete rule name=\"" + name + L"\"", &output, &why);

  /* Ask the firewall whether it is really gone instead of trusting the call. */
  ComPolicy policy;
  if (!policy.open()) {
    if (error) *error = "the Windows Firewall API is not reachable";
    return false;
  }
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
        const bool in_group = SUCCEEDED(rule->get_Grouping(&group)) && group &&
                              std::wstring(group) == kGroup;
        rule->get_Name(&name);
        const bool by_name = name && std::wstring(name).find(L"GexoNet-") == 0;
        if (in_group || by_name) {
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
  std::string list_error;
  const std::vector<std::string> rules = ListGexoNetRules(&list_error);
  for (const std::string& entry : rules) {
    /* Entries read "name -> program"; the rule name is everything before the arrow. */
    const size_t arrow = entry.find(" -> ");
    const std::string only_name = arrow == std::string::npos ? entry : entry.substr(0, arrow);
    const std::wstring name = WideFromUtf8(only_name);
    std::string output;
    std::string why;
    RunNetsh(L"advfirewall firewall delete rule name=\"" + name + L"\"", &output, &why);
  }
  const std::vector<std::string> left = ListGexoNetRules(&list_error);
  if (!left.empty()) {
    if (error) *error = "GexoNet rules are still present after removal";
    return false;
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
