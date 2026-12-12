#include "win/adapter_sampler.h"

#ifdef _WIN32

/* Order matters for the IP Helper API: winsock2 before windows, and the Vista
 * level target so MIB_IF_ROW2 and GetIfTable2 exist. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
/* iphlpapi.h only pulls in netioapi.h, where MIB_IF_ROW2 and GetIfTable2 live,
 * when the SDK target is Vista or later. Pin it so the include cannot silently
 * come up empty on a toolchain that defaults lower. */
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x06010000 /* NTDDI_VISTA */
#endif

#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <objbase.h>
#include <iphlpapi.h>
#include <netioapi.h>

#include <cstdio>

#if !defined(NTDDI_VISTA)
#error "This file needs the Vista-level SDK target for GetIfTable2"
#endif

namespace gx {

namespace {

std::string WideToUtf8(const wchar_t* w) {
  if (!w || !*w) return std::string();
  const int need = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
  if (need <= 1) return std::string();
  std::string out(static_cast<size_t>(need - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), need, nullptr, nullptr);
  return out;
}

std::string GuidToString(const GUID& g) {
  wchar_t buf[64] = {0};
  if (StringFromGUID2(g, buf, 64) <= 0) return std::string();
  return WideToUtf8(buf);
}

}  // namespace

bool sampleAdapters(std::vector<AdapterSample>* out, std::string* error) {
  if (!out) return false;
  out->clear();

  PMIB_IF_TABLE2 table = nullptr;
  const NETIO_STATUS rc = GetIfTable2(&table);
  if (rc != NO_ERROR || !table) {
    if (error) {
      char buf[128];
      std::snprintf(buf, sizeof(buf), "GetIfTable2 failed with %lu",
                    static_cast<unsigned long>(rc));
      *error = buf;
    }
    return false;
  }

  for (ULONG i = 0; i < table->NumEntries; ++i) {
    const MIB_IF_ROW2& row = table->Table[i];
    if (row.OperStatus != IfOperStatusUp) continue;

    AdapterSample s;
    s.id = GuidToString(row.InterfaceGuid);
    s.name = WideToUtf8(row.Description);
    if (s.name.empty()) s.name = WideToUtf8(row.Alias);
    s.in_octets = row.InOctets;
    s.out_octets = row.OutOctets;
    s.link_in_bps = row.ReceiveLinkSpeed;
    s.link_out_bps = row.TransmitLinkSpeed;
    s.loopback = (row.Type == IF_TYPE_SOFTWARE_LOOPBACK);
    s.tunnel = (row.Type == IF_TYPE_TUNNEL);
    out->push_back(s);
  }

  FreeMibTable(table);
  return true;
}

}  // namespace gx

#else

namespace gx {
bool sampleAdapters(std::vector<AdapterSample>* out, std::string* error) {
  if (out) out->clear();
  if (error) *error = "adapter counters are Windows only";
  return false;
}
}  // namespace gx

#endif
