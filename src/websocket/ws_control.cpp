#include "websocket/ws_control.h"

#include <iostream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <tsqueue.hpp>

#include "ui_schema.h"
#include "websocket/web_socket_server.h"

extern Tsqueue<std::unique_ptr<AudioActionItem>> audio_queue;

namespace ws_control {

namespace {

using nlohmann::json;

bool GetInt(const json& msg, const char* key, int& out) {
  auto it = msg.find(key);
  if (it == msg.end() || !it->is_number()) return false;
  out = it->get<int>();
  return true;
}

std::string FormatValue(double v) {
  std::ostringstream ss;
  ss.precision(10);
  ss << v;
  return ss.str();
}

}  // namespace

ParsedMessage ParseClientMessage(const std::string& text) {
  ParsedMessage result;
  json msg = json::parse(text, nullptr, /*allow_exceptions=*/false);
  if (msg.is_discarded() || !msg.is_object()) {
    result.error = "not a JSON object";
    return result;
  }
  const std::string type = msg.value("type", "");

  if (type == "hello") {
    result.wants_audio = msg.value("audio", true);
    return result;
  }

  // The schema is the same for the whole run: answered from here, without the
  // audio thread.
  if (type == "schema") {
    result.wants_schema = true;
    return result;
  }

  if (type == "list") {
    auto action = std::make_unique<AudioActionItem>(AudioAction::WS_QUERY);
    action->ws_query = "list";
    result.action = std::move(action);
    return result;
  }

  int id = -1;
  if (!GetInt(msg, "id", id) || id < 0) {
    result.error = "missing generator id";
    return result;
  }

  if (type == "state") {
    auto action = std::make_unique<AudioActionItem>(AudioAction::WS_QUERY);
    action->ws_query = "state";
    action->soundgen_num = id;
    action->ws_waveform = msg.value("waveform", false);
    result.action = std::move(action);
  } else if (type == "set") {
    auto param = msg.find("param");
    auto value = msg.find("value");
    if (param == msg.end() || !param->is_string() || value == msg.end() ||
        !value->is_number()) {
      result.error = "set needs a string param and a number value";
      return result;
    }
    auto action = std::make_unique<AudioActionItem>(AudioAction::UPDATE);
    action->mixer_soundgen_idx = id;
    action->fx_id = -1;
    int buf = -1;
    if (GetInt(msg, "buf", buf)) action->buf_id = buf;
    // "fx": N targets the generator's fxN (set gen:fxN:param); param
    // "active" turns it on or off.
    int fx = -1;
    if (GetInt(msg, "fx", fx) && fx >= 0) action->fx_id = fx;
    action->param_name = param->get<std::string>();
    action->param_val = FormatValue(value->get<double>());
    result.action = std::move(action);
  } else if (type == "note") {
    int note = -1;
    // 0 is a real note: the drumsynth's kick.
    if (!GetInt(msg, "note", note) || note < 0 || note > 127) {
      result.error = "note needs a MIDI note 0-127";
      return result;
    }
    const bool on = msg.value("on", true);
    auto action = std::make_unique<AudioActionItem>(
        on ? AudioAction::MIDI_NOTE_ON : AudioAction::MIDI_NOTE_OFF);
    action->soundgen_num = id;
    action->notes = {note};
    action->velocity =
        on ? std::max(1, std::min(127, msg.value("vel", 100))) : 0;
    action->duration = 0;  // held until the client sends note off
    result.action = std::move(action);
  } else {
    result.error = "unknown message type '" + type + "'";
  }
  return result;
}

void HandleClientMessage(WebsocketServer& server, int client_fd,
                         const std::string& text) {
  auto parsed = ParseClientMessage(text);
  if (!parsed.error.empty()) {
    std::cerr << "WebSocket: ignoring message (" << parsed.error << ")\n";
    return;
  }
  if (parsed.wants_audio) server.setWantsAudio(client_fd, *parsed.wants_audio);
  if (parsed.wants_schema)
    server.sendTextTo(client_fd, SBAudio::UiSchemaJson());
  if (parsed.action) audio_queue.push(std::move(parsed.action));
}

}  // namespace ws_control
