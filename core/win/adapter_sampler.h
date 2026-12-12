#ifndef GX_WIN_ADAPTER_SAMPLER_H
#define GX_WIN_ADAPTER_SAMPLER_H

#include <string>
#include <vector>

#include "common/adapter_sample.h"

namespace gx {

/* Reads every interface that is up, through GetIfTable2. Returns false and
 * fills error on failure. Windows only. */
bool sampleAdapters(std::vector<AdapterSample>* out, std::string* error);

}  // namespace gx

#endif
