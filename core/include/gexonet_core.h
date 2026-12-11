/* GexoNet core: the C ABI the Flutter side calls through dart:ffi.
 *
 * Everything crossing this boundary is a fixed-width value or a UTF-8 JSON
 * string owned by the core and released with gexonet_free_string. The ABI is
 * versioned; a mismatch is refused rather than interpreted.
 */
#ifndef GEXONET_CORE_H
#define GEXONET_CORE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GEXONET_ABI_VERSION 1u

/* A DLL with no exports produces no import library and no symbols for Dart to
 * look up, so the export attribute is part of the contract, not a detail. */
#if defined(_WIN32)
#if defined(GEXONET_CORE_BUILD)
#define GEXONET_API __declspec(dllexport)
#else
#define GEXONET_API __declspec(dllimport)
#endif
#else
#define GEXONET_API __attribute__((visibility("default")))
#endif

/* Events pushed from the core to Dart. Payload is UTF-8 JSON. */
typedef void (*GxEventCallback)(const char* event_name, const char* payload_json, void* user);

/* Returns GEXONET_ABI_VERSION. Call first; refuse to continue on a mismatch. */
GEXONET_API uint32_t gexonet_abi_version(void);

/* Starts the ETW consumer and the adapter sampler. Returns 0 on success and
 * writes a JSON error object to error_json (free with gexonet_free_string). */
GEXONET_API int32_t gexonet_start(const char* config_json, GxEventCallback cb, void* user,
                      char** error_json);

/* Stops sampling and flushes the current minute. Idempotent. */
GEXONET_API void gexonet_stop(void);

/* Mutating request: rules.set, rules.clear, limits.upsert, limits.delete,
 * settings.update, firewall.revert_all. Returns JSON or NULL on failure. */
GEXONET_API char* gexonet_request(const char* method, const char* params_json);

/* Read-only query: snapshot.live, apps.list, history.series, history.by_app,
 * history.by_endpoint, rules.list, limits.list, db.stats. */
GEXONET_API char* gexonet_query(const char* method, const char* params_json);

GEXONET_API void gexonet_free_string(char* s);

#ifdef __cplusplus
}
#endif

#endif /* GEXONET_CORE_H */
