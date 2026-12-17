#include "ui_schema.h"

#include <fx/basicfilterpass.h>
#include <fx/diffuser.h>
#include <fx/distortion.h>
#include <fx/djeq.h>
#include <fx/dynamics_processor.h>
#include <fx/genz.h>
#include <fx/granulate.h>
#include <fx/lofi_crusher.h>
#include <fx/modfilter.h>
#include <fx/modular_delay.h>
#include <fx/resonator.h>
#include <fx/reverb.h>
#include <fx/stereodelay.h>
#include <fx/transverb.h>
#include <fx/waveform_sculptor.h>
#include <fx/waveshaper.h>

#include <nlohmann/json.hpp>

#include "drum_synth.h"
#include "drumsampler.h"
#include "fmsynth.h"
#include "granular_looper.h"
#include "imagesounder.h"
#include "subsynth.h"
#include "wavsynth.h"

namespace SBAudio {

namespace {

using nlohmann::json;

const char* KindName(UiKind k) {
  switch (k) {
    case UiKind::kSlider:
      return "slider";
    case UiKind::kLog:
      return "log";
    case UiKind::kInt:
      return "int";
    case UiKind::kToggle:
      return "toggle";
    case UiKind::kChoice:
      return "choice";
    case UiKind::kTrigger:
      return "trigger";
  }
  return "slider";
}

// {"params":[{"name","group","label","kind","min","max"[,"choices"]},...]}
template <class T>
json Describe(UiTable<T> table) {
  json params = json::array();
  for (const auto& d : table) {
    const UiSpec& s = d.spec;
    json p = {{"name", s.name},   {"group", s.group},
              {"label", s.label}, {"kind", KindName(s.kind)},
              {"min", s.min},     {"max", s.max}};
    if (s.choices) {
      json choices = json::array();
      std::string all = s.choices;
      size_t start = 0;
      while (true) {
        size_t bar = all.find('|', start);
        choices.push_back(all.substr(start, bar - start));
        if (bar == std::string::npos) break;
        start = bar + 1;
      }
      p["choices"] = std::move(choices);
    }
    params.push_back(std::move(p));
  }
  return {{"params", std::move(params)}};
}

std::string Build() {
  // Keys are the gen_type names in the "gens" list and the UiType() of each
  // effect, which is also its add_fx name.
  json gens = {
      {"fmsynth", Describe(FMSynth::UiParams())},
      {"subsynth", Describe(SubSynth::UiParams())},
      {"looper", Describe(GranularLooper::UiParams())},
      {"drumsynth", Describe(DrumSynth::UiParams())},
      {"sample", Describe(DrumSampler::UiParams())},
      {"wavsynth", Describe(WavSynth::UiParams())},
      {"imagesounder", Describe(ImageSounder::UiParams())},
  };
  json fx = {
      {"delay", Describe(StereoDelay::UiParams())},
      {"distort", Describe(Distortion::UiParams())},
      {"djeq", Describe(DjEq::UiParams())},
      {"filter", Describe(FilterPass::UiParams())},
      {"genz", Describe(GenZ::UiParams())},
      {"resonator", Describe(Resonator::UiParams())},
      {"reverb", Describe(Reverb::UiParams())},
      {"transverb", Describe(Transverb::UiParams())},
      {"diffuser", Describe(Diffuser::UiParams())},
      {"compressor", Describe(DynamicsProcessor::UiParams())},
      {"moddelay", Describe(ModDelay::UiParams())},
      {"modfilter", Describe(ModFilter::UiParams())},
      {"waveshape", Describe(WaveShaper::UiParams())},
      {"granulate", Describe(Granulate::UiParams())},
      {"sculptor", Describe(WaveformSculptor::UiParams())},
      {"lofi", Describe(LoFiCrusher::UiParams())},
  };
  return json{{"type", "schema"}, {"gens", gens}, {"fx", fx}}.dump();
}

}  // namespace

const std::string& UiSchemaJson() {
  static const std::string kSchema = Build();
  return kSchema;
}

}  // namespace SBAudio
