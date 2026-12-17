#pragma once

// Pure POSIX socket WebSocket server — no ASIO, no WebSocketPP.
// Avoids the link_asio_1_30_2 namespace clash with Ableton Link.

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

// One decoded client→server frame.
struct WsFrame {
  bool fin{true};
  uint8_t opcode{0};  // 0 continuation, 1 text, 2 binary, 8 close, 9 ping
  std::string payload;
};

// Pulls every complete frame off the front of `buf` (unmasking as needed)
// and leaves any trailing partial frame in place. Returns false on a
// protocol error (e.g. an absurd length), after which the client should be
// dropped.
bool DecodeWsFrames(std::string& buf, std::vector<WsFrame>& out);

class WebsocketServer {
 public:
  WebsocketServer() = default;
  ~WebsocketServer();

  // Blocking — call from a dedicated thread. Returns when stop() is called.
  void run(int port);
  void stop();

  // Send raw float audio data as a binary WebSocket frame to all clients.
  // byte_len is the number of bytes (not floats).
  void sendData(const float* data, size_t byte_len);

  // Send a UTF-8 text WebSocket frame (e.g. a JSON message) to all clients.
  // Text frames let clients tell these apart from the binary audio stream.
  void sendText(const std::string& text);
  // The same, to one client only (no-op if it has gone).
  void sendTextTo(int client_fd, const std::string& text);

  size_t numConnections();

  // Called on the server thread for each complete text message a client
  // sends. client_fd identifies the sender (e.g. for setWantsAudio).
  using TextHandler =
      std::function<void(int client_fd, const std::string& text)>;
  void setTextHandler(TextHandler handler);

  // Control-only clients (e.g. jsEQ's instrument tabs) can opt out of the
  // binary audio stream. Clients get it by default.
  void setWantsAudio(int client_fd, bool wants);

 private:
  struct Client {
    int fd{-1};
    bool wants_audio{true};
  };

  void readFromClients(const std::vector<int>& readable);
  void dropClient(int fd);
  bool doHandshake(int client_fd);
  bool sendFrame(int fd, uint8_t opcode, const void* data, size_t len);
  void broadcast(uint8_t opcode, const void* data, size_t len,
                 bool audio = false);

  int server_fd_{-1};
  std::vector<Client> clients_;
  // Server-thread only: partial frames and fragmented messages per client.
  std::map<int, std::string> read_bufs_;
  std::map<int, std::string> partial_msgs_;
  TextHandler text_handler_;
  std::mutex clients_mutex_;
  std::atomic<bool> running_{false};
};
