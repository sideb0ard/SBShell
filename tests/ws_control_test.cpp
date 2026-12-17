// cppcheck-suppress-file syntaxError
#include "websocket/ws_control.h"

#include <arpa/inet.h>
#include <gtest/gtest.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <vector>

#include "grain_cloud.h"
#include "ui_state.h"
#include "websocket/web_socket_server.h"

namespace {

// What a jsEQ client receives as "state" for this generator, via the same
// path the mixer uses: CaptureUi into a UiState, then JSON.
std::string StateBody(SBAudio::SoundGenerator& g, bool waveform) {
  auto st = std::make_unique<SBAudio::UiState>();
  st->Reset(SBAudio::UiState::Kind::kState);
  g.CaptureUi(*st, waveform);
  return SBAudio::UiStateBodyJson(*st);
}

using nlohmann::json;

// A client->server frame: always masked, as browsers send them.
std::string ClientFrame(const std::string& payload, uint8_t opcode = 0x1,
                        bool fin = true) {
  std::string f;
  f += static_cast<char>((fin ? 0x80 : 0x00) | opcode);
  const uint8_t mask[4] = {0x12, 0x34, 0x56, 0x78};
  size_t len = payload.size();
  if (len <= 125) {
    f += static_cast<char>(0x80 | len);
  } else if (len <= 65535) {
    f += static_cast<char>(0x80 | 126);
    f += static_cast<char>((len >> 8) & 0xFF);
    f += static_cast<char>(len & 0xFF);
  } else {
    f += static_cast<char>(0x80 | 127);
    for (int i = 0; i < 8; i++)
      f += static_cast<char>((uint64_t(len) >> (56 - 8 * i)) & 0xFF);
  }
  for (uint8_t m : mask) f += static_cast<char>(m);
  for (size_t i = 0; i < len; i++)
    f += static_cast<char>(payload[i] ^ mask[i % 4]);
  return f;
}

// ── frame decoding ──────────────────────────────────────────────────────

TEST(WsFramesTest, DecodesMaskedTextFrame) {
  std::string buf = ClientFrame(R"({"type":"list"})");
  std::vector<WsFrame> frames;
  ASSERT_TRUE(DecodeWsFrames(buf, frames));
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_EQ(frames[0].opcode, 0x1);
  EXPECT_TRUE(frames[0].fin);
  EXPECT_EQ(frames[0].payload, R"({"type":"list"})");
  EXPECT_TRUE(buf.empty());
}

TEST(WsFramesTest, KeepsPartialFrameUntilComplete) {
  std::string whole = ClientFrame("hello") + ClientFrame(std::string(300, 'x'));
  std::vector<WsFrame> frames;
  std::string buf;
  // Feed one byte at a time, like a slow TCP stream.
  for (char c : whole) {
    buf += c;
    ASSERT_TRUE(DecodeWsFrames(buf, frames));
  }
  ASSERT_EQ(frames.size(), 2u);
  EXPECT_EQ(frames[0].payload, "hello");
  EXPECT_EQ(frames[1].payload, std::string(300, 'x'));  // 16-bit length
  EXPECT_TRUE(buf.empty());
}

TEST(WsFramesTest, RejectsHugePayload) {
  std::string buf;
  buf += static_cast<char>(0x81);
  buf += static_cast<char>(0x80 | 127);
  for (int i = 0; i < 8; i++) buf += static_cast<char>(i == 3 ? 0x10 : 0);
  std::vector<WsFrame> frames;
  EXPECT_FALSE(DecodeWsFrames(buf, frames));
}

// ── message parsing ─────────────────────────────────────────────────────

TEST(WsControlTest, ListAndStateBecomeQueries) {
  auto list = ws_control::ParseClientMessage(R"({"type":"list"})");
  ASSERT_TRUE(list.action);
  EXPECT_EQ(list.action->type, AudioAction::WS_QUERY);
  EXPECT_EQ(list.action->ws_query, "list");

  auto state = ws_control::ParseClientMessage(
      R"({"type":"state","id":3,"waveform":true})");
  ASSERT_TRUE(state.action);
  EXPECT_EQ(state.action->ws_query, "state");
  EXPECT_EQ(state.action->soundgen_num, 3);
  EXPECT_TRUE(state.action->ws_waveform);
}

TEST(WsControlTest, SetBecomesUpdateLikeTheInterpreter) {
  auto m = ws_control::ParseClientMessage(
      R"({"type":"set","id":2,"param":"grain_ms","value":42.5})");
  ASSERT_TRUE(m.action) << m.error;
  EXPECT_EQ(m.action->type, AudioAction::UPDATE);
  EXPECT_EQ(m.action->mixer_soundgen_idx, 2);
  EXPECT_EQ(m.action->param_name, "grain_ms");
  EXPECT_DOUBLE_EQ(std::stod(m.action->param_val), 42.5);
  EXPECT_EQ(m.action->fx_id, -1);
  EXPECT_EQ(m.action->buf_id, -1);

  auto b = ws_control::ParseClientMessage(
      R"({"type":"set","id":2,"param":"tune","value":-12,"buf":1})");
  ASSERT_TRUE(b.action);
  EXPECT_EQ(b.action->buf_id, 1);
}

TEST(WsControlTest, NoteOnAndOff) {
  auto on = ws_control::ParseClientMessage(
      R"({"type":"note","id":1,"note":64,"vel":90,"on":true})");
  ASSERT_TRUE(on.action);
  EXPECT_EQ(on.action->type, AudioAction::MIDI_NOTE_ON);
  EXPECT_EQ(on.action->notes, std::vector<int>{64});
  EXPECT_EQ(on.action->velocity, 90);
  EXPECT_EQ(on.action->duration, 0);

  auto off = ws_control::ParseClientMessage(
      R"({"type":"note","id":1,"note":64,"on":false})");
  ASSERT_TRUE(off.action);
  EXPECT_EQ(off.action->type, AudioAction::MIDI_NOTE_OFF);
}

TEST(WsControlTest, HelloSetsAudioPreference) {
  auto m = ws_control::ParseClientMessage(R"({"type":"hello","audio":false})");
  EXPECT_FALSE(m.action);
  ASSERT_TRUE(m.wants_audio.has_value());
  EXPECT_FALSE(*m.wants_audio);
}

TEST(WsControlTest, RejectsBadMessages) {
  EXPECT_FALSE(ws_control::ParseClientMessage("not json").error.empty());
  EXPECT_FALSE(ws_control::ParseClientMessage("[1,2]").error.empty());
  EXPECT_FALSE(ws_control::ParseClientMessage(R"({"type":"set","param":"pos"})")
                   .error.empty());
  EXPECT_FALSE(ws_control::ParseClientMessage(
                   R"({"type":"set","id":1,"param":"pos","value":"x"})")
                   .error.empty());
  EXPECT_FALSE(
      ws_control::ParseClientMessage(R"({"type":"note","id":1,"note":128})")
          .error.empty());
  EXPECT_FALSE(ws_control::ParseClientMessage(R"({"type":"bogus","id":1})")
                   .error.empty());
}

// ── GrainCloud state for the UI ─────────────────────────────────────────

TEST(WsControlTest, GrainCloudStateJson) {
  auto fb = std::make_unique<SBAudio::FileBuffer>();
  fb->num_channels_ = 1;
  fb->GetAudioBuffer()->assign(SAMPLE_RATE, 0.5);
  fb->ComputeOverview();
  SBAudio::GrainCloud gc(std::move(fb));
  gc.SetParam("pos", 25);
  gc.SetParam("rate", 100);
  gc.SetParam("grain_ms", 200);
  midi_event ev;
  ev.data1 = 67;
  ev.data2 = 100;
  gc.NoteOn(ev);
  mixer_timing_info t{};
  t.bpm = 120;
  for (int i = 0; i < 4410; i++) {
    t.cur_sample = i;
    gc.GenNext(t);
  }

  json s = json::parse(StateBody(gc, true));
  EXPECT_DOUBLE_EQ(s["params"]["rate"].get<double>(), 100.0);
  EXPECT_DOUBLE_EQ(s["params"]["grain_ms"].get<double>(), 200.0);
  ASSERT_EQ(s["bufs"].size(), 1u);
  EXPECT_NEAR(s["bufs"][0]["pos"].get<double>(), 25.0, 1e-9);
  EXPECT_NEAR(s["bufs"][0]["playhead"].get<double>(), 0.25, 1e-6);
  ASSERT_EQ(s["bufs"][0]["waveform"].size(),
            (size_t)SBAudio::FileBuffer::kOverviewPoints);
  EXPECT_NEAR(s["bufs"][0]["waveform"][10].get<double>(), 0.5, 1e-6);
  ASSERT_EQ(s["notes"].size(), 1u);
  EXPECT_EQ(s["notes"][0][0].get<int>(), 67);
  // 100 ms at 100 grains/s with 200 ms grains: ~10 grains alive
  EXPECT_GE(s["grains"].size(), 8u);
  for (auto& g : s["grains"]) {
    EXPECT_EQ(g[0].get<int>(), 0);
    double pos = g[1].get<double>();
    EXPECT_GE(pos, 0.25);
    EXPECT_LT(pos, 0.25 + 0.2 * 1.5);  // started at 25%, pitched up a fifth
  }
  // No waveform unless asked: it's the bulk of the message.
  json lite = json::parse(StateBody(gc, false));
  EXPECT_FALSE(lite["bufs"][0].contains("waveform"));
}

// ── live socket round trip ──────────────────────────────────────────────

int ConnectAndHandshake(int port) {
  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  for (int tries = 0; tries < 50; tries++) {
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  std::string req =
      "GET / HTTP/1.1\r\nHost: localhost\r\nUpgrade: websocket\r\n"
      "Connection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
      "Sec-WebSocket-Version: 13\r\n\r\n";
  ::send(fd, req.data(), req.size(), 0);
  char buf[512];
  ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
  std::string resp(buf, n > 0 ? n : 0);
  EXPECT_NE(resp.find("101 Switching Protocols"), std::string::npos);
  // RFC 6455's example key/accept pair.
  EXPECT_NE(resp.find("s3pPLMBiTxaQ9kYGzzhZRbK+xOo="), std::string::npos);
  timeval tv{0, 300000};
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  return fd;
}

// Reads whatever arrives within the receive timeout.
std::string ReadAvailable(int fd) {
  std::string out;
  char buf[65536];
  while (true) {
    ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
    if (n <= 0) break;
    out.append(buf, n);
  }
  return out;
}

TEST(WsServerTest, HandshakeHeaderIsCaseInsensitive) {
  const int port = 19000 + (getpid() % 1000);
  WebsocketServer server;
  std::thread th([&] { server.run(port); });
  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  for (int tries = 0; tries < 50; tries++) {
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  // Lowercase header names, as Node's WebSocket client sends them.
  std::string req =
      "GET / HTTP/1.1\r\nhost: localhost\r\nupgrade: websocket\r\n"
      "connection: Upgrade\r\nsec-websocket-key:   "
      "dGhlIHNhbXBsZSBub25jZQ==\r\nsec-websocket-version: 13\r\n\r\n";
  ::send(fd, req.data(), req.size(), 0);
  char buf[512];
  ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
  std::string resp(buf, n > 0 ? n : 0);
  EXPECT_NE(resp.find("s3pPLMBiTxaQ9kYGzzhZRbK+xOo="), std::string::npos)
      << resp;
  ::close(fd);
  server.stop();
  th.join();
}

TEST(WsServerTest, ReceivesTextAndHonoursAudioOptOut) {
  const int port = 18000 + (getpid() % 1000);
  WebsocketServer server;
  std::mutex mu;
  std::vector<std::string> received;
  server.setTextHandler([&](int fd, const std::string& text) {
    auto parsed = ws_control::ParseClientMessage(text);
    if (parsed.wants_audio) server.setWantsAudio(fd, *parsed.wants_audio);
    std::lock_guard<std::mutex> lock(mu);
    received.push_back(text);
  });
  std::thread th([&] { server.run(port); });

  int audio_client = ConnectAndHandshake(port);
  int control_client = ConnectAndHandshake(port);

  std::string hello = ClientFrame(R"({"type":"hello","audio":false})");
  ::send(control_client, hello.data(), hello.size(), 0);
  // Two messages in one TCP write, the second fragmented across two frames.
  std::string two = ClientFrame(R"({"type":"list"})") +
                    ClientFrame(R"({"type":"st)", 0x1, false) +
                    ClientFrame(R"(ate","id":1})", 0x0, true);
  ::send(control_client, two.data(), two.size(), 0);

  for (int i = 0; i < 100; i++) {
    {
      std::lock_guard<std::mutex> lock(mu);
      if (received.size() >= 3) break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  {
    std::lock_guard<std::mutex> lock(mu);
    ASSERT_EQ(received.size(), 3u);
    EXPECT_EQ(received[1], R"({"type":"list"})");
    EXPECT_EQ(received[2], R"({"type":"state","id":1})");
  }

  float samples[64] = {};
  server.sendData(samples, sizeof(samples));
  server.sendText(R"({"type":"gens","gens":[]})");

  std::string to_audio = ReadAvailable(audio_client);
  std::string to_control = ReadAvailable(control_client);
  // Audio client: binary frame (0x82) then text frame (0x81).
  ASSERT_GE(to_audio.size(), 2u);
  EXPECT_EQ((uint8_t)to_audio[0], 0x82);
  EXPECT_NE(to_audio.find("gens"), std::string::npos);
  // Control client: only the text frame.
  ASSERT_GE(to_control.size(), 2u);
  EXPECT_EQ((uint8_t)to_control[0], 0x81);
  EXPECT_EQ(to_control.find('\x82'), std::string::npos);

  ::close(audio_client);
  ::close(control_client);
  server.stop();
  th.join();
}

}  // namespace
