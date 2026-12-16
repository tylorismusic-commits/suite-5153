// Suite 5153 — LV2 plugin
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Control ports mirror the CLAP parameter ids: port = kPortFirstParam + ParamId.
#include <lv2/atom/atom.h>
#include <lv2/atom/util.h>
#include <lv2/core/lv2.h>
#include <lv2/state/state.h>
#include <lv2/time/time.h>
#include <lv2/urid/urid.h>

#include <dlfcn.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "dsp/engine.hpp"
#include "params.hpp"
#include "version.hpp"

namespace {

constexpr const char* kStateUri =
    "https://github.com/tylorismusic-commits/suite-5153#state";

enum Port : uint32_t {
  PORT_AUDIO_IN_L = 0,
  PORT_AUDIO_IN_R = 1,
  PORT_AUDIO_OUT_L = 2,
  PORT_AUDIO_OUT_R = 3,
  PORT_FIRST_PARAM = 4,
  PORT_IN_PEAK_L = PORT_FIRST_PARAM + s5153::P_COUNT,
  PORT_IN_PEAK_R,
  PORT_OUT_PEAK_L,
  PORT_OUT_PEAK_R,
  PORT_LATENCY,
  PORT_TIME,
  PORT_COUNT
};

std::string bundleDirectory() {
  Dl_info info{};
  if (dladdr(reinterpret_cast<void*>(&bundleDirectory), &info) && info.dli_fname) {
    std::string path = info.dli_fname;
    const size_t slash = path.rfind('/');
    if (slash != std::string::npos) return path.substr(0, slash);
  }
  return ".";
}

struct Plugin {
  float sampleRate = 48000.0f;
  float lastPort[s5153::P_COUNT] = {};
  bool portsSeen = false;
  s5153::Shared shared;
  s5153::Engine engine;
  s5153::Meters meters;
  std::unique_ptr<float*[]> ports;
  std::string bundleDir;

  float* audioInL = nullptr;
  float* audioInR = nullptr;
  float* audioOutL = nullptr;
  float* audioOutR = nullptr;
  float* inPeakL = nullptr;
  float* inPeakR = nullptr;
  float* outPeakL = nullptr;
  float* outPeakR = nullptr;
  float* latency = nullptr;
  bool restored = false;
  uint32_t stateKey = 0;
  uint32_t chunkType = 0;
  const LV2_URID_Map* map = nullptr;
  const LV2_URID_Unmap* unmap = nullptr;
  const LV2_Atom_Sequence* timePort = nullptr;
  LV2_URID positionUrid = 0;
  LV2_URID bpmUrid = 0;
  LV2_URID floatUrid = 0;
};

LV2_Handle instantiate(const LV2_Descriptor*, double rate, const char*,
                       const LV2_Feature* const* features) {
  auto* p = new Plugin();
  p->sampleRate = static_cast<float>(rate > 0.0 ? rate : 48000.0);
  p->bundleDir = bundleDirectory();
  for (const LV2_Feature* const* f = features; f && *f; ++f) {
    if (!std::strcmp((*f)->URI, LV2_URID__map) && (*f)->data) {
      p->map = static_cast<const LV2_URID_Map*>(static_cast<const void*>((*f)->data));
    } else if (!std::strcmp((*f)->URI, LV2_URID__unmap) && (*f)->data) {
      p->unmap = static_cast<const LV2_URID_Unmap*>(static_cast<const void*>((*f)->data));
    }
  }
  if (p->map) {
    p->stateKey = p->map->map(p->map->handle, kStateUri);
    p->chunkType = p->map->map(p->map->handle, LV2_ATOM__Chunk);
    p->positionUrid = p->map->map(p->map->handle, LV2_TIME__Position);
    p->bpmUrid = p->map->map(p->map->handle, LV2_TIME__beatsPerMinute);
    p->floatUrid = p->map->map(p->map->handle, LV2_ATOM__Float);
  }
  p->engine.prepare(p->sampleRate, p->bundleDir);
  p->engine.setControls(s5153::controlsFrom(p->shared));
  return p;
}

void connectPort(LV2_Handle handle, uint32_t port, void* data) {
  auto* p = static_cast<Plugin*>(handle);
  switch (port) {
    case PORT_AUDIO_IN_L: p->audioInL = static_cast<float*>(data); break;
    case PORT_AUDIO_IN_R: p->audioInR = static_cast<float*>(data); break;
    case PORT_AUDIO_OUT_L: p->audioOutL = static_cast<float*>(data); break;
    case PORT_AUDIO_OUT_R: p->audioOutR = static_cast<float*>(data); break;
    case PORT_IN_PEAK_L: p->inPeakL = static_cast<float*>(data); break;
    case PORT_IN_PEAK_R: p->inPeakR = static_cast<float*>(data); break;
    case PORT_OUT_PEAK_L: p->outPeakL = static_cast<float*>(data); break;
    case PORT_OUT_PEAK_R: p->outPeakR = static_cast<float*>(data); break;
    case PORT_LATENCY: p->latency = static_cast<float*>(data); break;
    case PORT_TIME:
      p->timePort = static_cast<const LV2_Atom_Sequence*>(data);
      break;
    default:
      if (!p->ports) {
        p->ports = std::make_unique<float*[]>(PORT_COUNT);
        std::memset(p->ports.get(), 0, sizeof(float*) * PORT_COUNT);
      }
      if (port < PORT_COUNT) p->ports[port] = static_cast<float*>(data);
      break;
  }
}

void activate(LV2_Handle handle) {
  auto* p = static_cast<Plugin*>(handle);
  p->engine.reset();
  p->shared.hostTempo.store(false, std::memory_order_relaxed);
  p->engine.setControls(s5153::controlsFrom(p->shared));
  if (p->latency) *p->latency = static_cast<float>(p->engine.latencySamples());
}

void run(LV2_Handle handle, uint32_t frames) {
  auto* p = static_cast<Plugin*>(handle);
  if (!p->audioInL || !p->audioOutL) return;
  if (!p->audioInR) p->audioInR = p->audioInL;
  if (!p->audioOutR) p->audioOutR = p->audioOutL;

  if (p->ports) {
    if (p->restored) {
      for (uint32_t i = 0; i < s5153::P_COUNT; ++i) {
        float* v = p->ports[PORT_FIRST_PARAM + i];
        if (v) p->lastPort[i] = *v;
      }
      p->restored = false;
    } else {
      for (uint32_t i = 0; i < s5153::P_COUNT; ++i) {
        float* v = p->ports[PORT_FIRST_PARAM + i];
        if (!v) continue;
        if (!p->portsSeen || *v != p->lastPort[i]) {
          p->shared.setFromHost(i, static_cast<double>(*v));
          p->lastPort[i] = *v;
        }
      }
    }
    p->portsSeen = true;
  }

  // Read host transport tempo (time:Position beatsPerMinute) when present.
  if (p->timePort && p->positionUrid && p->bpmUrid && p->floatUrid) {
    auto* seq = const_cast<LV2_Atom_Sequence*>(p->timePort);
    LV2_ATOM_SEQUENCE_FOREACH(seq, ev) {
      if (ev->body.type != p->positionUrid) continue;
      const auto* obj = reinterpret_cast<const LV2_Atom_Object*>(&ev->body);
      const LV2_Atom* bpmAtom = nullptr;
      LV2_Atom_Object_Query query[] = {
          {p->bpmUrid, &bpmAtom},
          LV2_ATOM_OBJECT_QUERY_END,
      };
      lv2_atom_object_query(obj, query);
      if (bpmAtom && bpmAtom->type == p->floatUrid &&
          bpmAtom->size == sizeof(float)) {
        const float bpm = reinterpret_cast<const LV2_Atom_Float*>(bpmAtom)->body;
        if (std::isfinite(bpm) && bpm > 20.0f && bpm < 400.0f) {
          p->shared.hostBpm.store(bpm, std::memory_order_relaxed);
          p->shared.hostTempo.store(true, std::memory_order_relaxed);
        }
      }
    }
  }

  p->engine.setControls(s5153::controlsFrom(p->shared));
  if (p->audioOutL != p->audioInL) {
    std::memcpy(p->audioOutL, p->audioInL, frames * sizeof(float));
  }
  if (p->audioOutR != p->audioInR) {
    std::memcpy(p->audioOutR, p->audioInR, frames * sizeof(float));
  }
  p->engine.process(p->audioOutL, p->audioOutR, static_cast<int>(frames), &p->meters);
  if (p->inPeakL) *p->inPeakL = p->meters.inPeakLDb;
  if (p->inPeakR) *p->inPeakR = p->meters.inPeakRDb;
  if (p->outPeakL) *p->outPeakL = p->meters.outPeakLDb;
  if (p->outPeakR) *p->outPeakR = p->meters.outPeakRDb;
  if (p->latency) *p->latency = static_cast<float>(p->engine.latencySamples());
}

void cleanup(LV2_Handle handle) { delete static_cast<Plugin*>(handle); }

// --------------------------------------------------------------- LV2 state

constexpr uint32_t kStateMagic = 0x35313533; // "5153"
constexpr uint32_t kStateVersion = 1;

LV2_State_Status stateSave(LV2_Handle handle, LV2_State_Store_Function store,
                           LV2_State_Handle storeHandle, uint32_t,
                           const LV2_Feature* const*) {
  auto* p = static_cast<Plugin*>(handle);
  if (!p->stateKey || !p->chunkType) return LV2_STATE_ERR_UNKNOWN;
  const uint32_t count = s5153::P_COUNT;
  std::vector<uint8_t> blob(12 + count * sizeof(double));
  std::memcpy(blob.data(), &kStateMagic, 4);
  std::memcpy(blob.data() + 4, &kStateVersion, 4);
  std::memcpy(blob.data() + 8, &count, 4);
  size_t offset = 12;
  for (uint32_t i = 0; i < count; ++i) {
    const double v = p->shared.get(i);
    std::memcpy(blob.data() + offset, &v, sizeof(double));
    offset += sizeof(double);
  }
  return store(storeHandle, p->stateKey, blob.data(), blob.size(), p->chunkType,
               LV2_STATE_IS_POD | LV2_STATE_IS_PORTABLE);
}

LV2_State_Status stateRestore(LV2_Handle handle, LV2_State_Retrieve_Function retrieve,
                              LV2_State_Handle stateHandle, uint32_t,
                              const LV2_Feature* const*) {
  auto* p = static_cast<Plugin*>(handle);
  if (!p->stateKey || !p->chunkType) return LV2_STATE_ERR_UNKNOWN;
  size_t size = 0;
  uint32_t type = 0;
  uint32_t flags = 0;
  const void* data = retrieve(stateHandle, p->stateKey, &size, &type, &flags);
  if (!data) return LV2_STATE_ERR_NO_PROPERTY;
  if (type != p->chunkType) return LV2_STATE_ERR_BAD_TYPE;
  const uint32_t count = s5153::P_COUNT;
  const size_t expected = 12 + count * sizeof(double);
  if (size != expected) return LV2_STATE_ERR_BAD_TYPE;
  const auto* bytes = static_cast<const uint8_t*>(data);
  uint32_t magic = 0, version = 0, stored = 0;
  std::memcpy(&magic, bytes, 4);
  std::memcpy(&version, bytes + 4, 4);
  std::memcpy(&stored, bytes + 8, 4);
  if (magic != kStateMagic || version != kStateVersion || stored != count) {
    return LV2_STATE_ERR_UNKNOWN;
  }
  size_t offset = 12;
  for (uint32_t i = 0; i < count; ++i) {
    double v = 0.0;
    std::memcpy(&v, bytes + offset, sizeof(double));
    offset += sizeof(double);
    p->shared.set(i, v);
  }
  p->restored = true;
  return LV2_STATE_SUCCESS;
}

const LV2_State_Interface kStateInterface = {stateSave, stateRestore};

const void* extensionData(const char* uri) {
  if (uri && !std::strcmp(uri, LV2_STATE__interface)) return &kStateInterface;
  return nullptr;
}

const LV2_Descriptor kDescriptor = {
    s5153::kPluginUri, instantiate, connectPort, activate, run, nullptr,
    cleanup, extensionData};

} // namespace

LV2_SYMBOL_EXPORT const LV2_Descriptor* lv2_descriptor(uint32_t index) {
  return index == 0 ? &kDescriptor : nullptr;
}
