#include "ui_state.h"

#include <algorithm>
#include <cstring>
#include <nlohmann/json.hpp>

namespace SBAudio {

void UiState::Reset(Kind k) {
  kind = k;
  num_gens = 0;
  id = -1;
  gen_type = "";
  missing = false;
  num_params = 0;
  detailed = false;
  num_bufs = 0;
  num_notes = 0;
  num_grains = 0;
  active = false;
  num_fx = 0;
  num_extras = 0;
}

void UiState::AddGen(int gen_id, const char* type, bool is_active) {
  if (num_gens < kMaxGens) gens[num_gens++] = {gen_id, type, is_active};
}

void UiState::AddParam(const char* name, double value) {
  if (num_params < kMaxParams) params[num_params++] = {name, value};
}

void UiState::AddExtra(const char* name, double value) {
  if (num_extras < kMaxExtras) extras[num_extras++] = {name, value};
}

UiState::Buf* UiState::AddBuf() {
  if (num_bufs >= kMaxBufs) return nullptr;
  Buf& b = bufs[num_bufs++];
  b.file[0] = '\0';
  b.num_params = 0;
  b.has_detected = false;
  b.detected_method = "";
  b.waveform_len = 0;
  return &b;
}

void UiState::AddBufParam(Buf& b, const char* name, double value) {
  if (b.num_params < kMaxBufParams) b.params[b.num_params++] = {name, value};
}

void UiState::SetBufFile(Buf& b, const std::string& path) {
  const size_t slash = path.rfind('/');
  const char* base =
      path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
  std::strncpy(b.file, base, kFileLen - 1);
  b.file[kFileLen - 1] = '\0';
}

void UiState::AddNote(int midi, bool releasing) {
  if (num_notes < kMaxNotes) notes[num_notes++] = {midi, releasing};
}

UiState::Fx* UiState::AddFx(int slot, const char* type, bool enabled) {
  if (num_fx >= kMaxFx) return nullptr;
  Fx& f = fx[num_fx++];
  f.slot = slot;
  f.type = type;
  f.enabled = enabled;
  f.num_params = 0;
  return &f;
}

void UiState::AddGrain(int buf, double pos, double progress, double gain,
                       double pitch_ratio) {
  if (num_grains < kMaxGrains)
    grains[num_grains++] = {buf, pos, progress, gain, pitch_ratio};
}

namespace {

nlohmann::json Body(const UiState& s) {
  using nlohmann::json;
  json params = json::object();
  for (int i = 0; i < s.num_params; i++)
    params[s.params[i].name] = s.params[i].value;
  json body = {{"params", params}};
  // [{"slot":0,"type":"delay","enabled":true,"params":{"ms":375,...}},...]
  json fx = json::array();
  for (int i = 0; i < s.num_fx; i++) {
    const UiState::Fx& f = s.fx[i];
    json fp = json::object();
    for (int p = 0; p < f.num_params; p++)
      fp[f.params[p].name] = f.params[p].value;
    fx.push_back({{"slot", f.slot},
                  {"type", f.type},
                  {"enabled", f.enabled},
                  {"params", std::move(fp)}});
  }
  body["fx"] = std::move(fx);
  if (!s.detailed) return body;

  json bufs = json::array();
  for (int i = 0; i < s.num_bufs; i++) {
    const UiState::Buf& b = s.bufs[i];
    json jb = {{"file", b.file}};
    for (int p = 0; p < b.num_params; p++)
      jb[b.params[p].name] = b.params[p].value;
    jb["detected"] = nullptr;
    if (b.has_detected)
      jb["detected"] = {{"midi", b.detected_midi},
                        {"confidence", b.detected_confidence},
                        {"method", b.detected_method}};
    if (b.waveform_len > 0)
      jb["waveform"] = std::vector<float>(b.waveform.begin(),
                                          b.waveform.begin() + b.waveform_len);
    bufs.push_back(std::move(jb));
  }
  json notes = json::array();
  for (int i = 0; i < s.num_notes; i++)
    notes.push_back({s.notes[i].midi, s.notes[i].releasing ? 1 : 0});
  // Each live grain: [buf, position 0-1, progress 0-1, gain, pitch ratio].
  json grains = json::array();
  for (int i = 0; i < s.num_grains; i++) {
    const auto& g = s.grains[i];
    grains.push_back({g.buf, g.pos, g.progress, g.gain, g.pitch_ratio});
  }
  body["bufs"] = std::move(bufs);
  body["notes"] = std::move(notes);
  body["grains"] = std::move(grains);
  body["active"] = s.active;
  for (int i = 0; i < s.num_extras; i++)
    body[s.extras[i].name] = s.extras[i].value;
  return body;
}

}  // namespace

std::string UiStateBodyJson(const UiState& s) {
  return Body(s).dump();
}

std::string UiStateToJson(const UiState& s,
                          const std::map<int, std::string>& names) {
  using nlohmann::json;
  if (s.kind == UiState::Kind::kList) {
    json gens = json::array();
    for (int i = 0; i < s.num_gens; i++) {
      const auto& g = s.gens[i];
      auto it = names.find(g.id);
      gens.push_back({{"id", g.id},
                      {"name", it != names.end() ? it->second
                                                 : "s" + std::to_string(g.id)},
                      {"gen_type", g.gen_type},
                      {"active", g.active}});
    }
    return json{{"type", "gens"}, {"gens", gens}}.dump();
  }
  if (s.missing)
    return json{{"type", "state"}, {"id", s.id}, {"error", "no such generator"}}
        .dump();
  return json{{"type", "state"},
              {"id", s.id},
              {"gen_type", s.gen_type},
              {"state", Body(s)}}
      .dump();
}

}  // namespace SBAudio
