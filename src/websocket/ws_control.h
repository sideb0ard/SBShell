#pragma once

// Control messages from websocket clients (e.g. jsEQ's instrument tabs).
//
// Clients send JSON text frames:
//   {"type":"hello","audio":false}            opt out of the audio stream
//   {"type":"list"}                           -> {"type":"gens",...}
//   {"type":"state","id":3,"waveform":true}   -> {"type":"state",...}
//   {"type":"set","id":3,"param":"pos","value":30}          set c:pos 30
//   {"type":"set","id":3,"param":"pos","value":30,"buf":1}  set c:buf[1]:pos
//   {"type":"note","id":3,"note":60,"vel":100,"on":true}    note on / off
//
// Each becomes an AudioActionItem on audio_queue, the same path the
// interpreter uses, so generators are only ever touched on the audio thread.
// The mixer answers list/state queries with sendText().

#include <audio_action_queue.h>

#include <memory>
#include <optional>
#include <string>

class WebsocketServer;

namespace ws_control {

struct ParsedMessage {
  std::unique_ptr<AudioActionItem> action;  // null if nothing to queue
  std::optional<bool> wants_audio;          // set by "hello"
  bool wants_schema{false};                 // "schema": reply to the sender
  std::string error;                        // non-empty if rejected
};

ParsedMessage ParseClientMessage(const std::string& text);

// Server-thread entry point: parse, apply hello, push the action.
void HandleClientMessage(WebsocketServer& server, int client_fd,
                         const std::string& text);

}  // namespace ws_control
