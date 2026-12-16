#include "websocket/ui_state_sender.h"

namespace SBAudio {

UiState* UiStateSender::Acquire() {
  for (auto& slot : slots_) {
    int expected = kFree;
    if (slot.state.compare_exchange_strong(expected, kFilling,
                                           std::memory_order_acquire))
      return &slot.data;
  }
  dropped_.fetch_add(1, std::memory_order_relaxed);
  return nullptr;
}

UiStateSender::Slot* UiStateSender::SlotOf(UiState* s) {
  for (auto& slot : slots_)
    if (&slot.data == s) return &slot;
  return nullptr;
}

void UiStateSender::Publish(UiState* s) {
  Slot* slot = SlotOf(s);
  if (!slot) return;
  slot->state.store(kReady, std::memory_order_release);
  seq_.fetch_add(1, std::memory_order_release);
  seq_.notify_one();  // wakes Run(): no lock, no allocation
}

void UiStateSender::Release(UiState* s) {
  if (Slot* slot = SlotOf(s))
    slot->state.store(kFree, std::memory_order_release);
}

void UiStateSender::Run(const SendFn& send, const NamesFn& names) {
  uint32_t seen = seq_.load(std::memory_order_acquire);
  while (!stop_.load(std::memory_order_acquire)) {
    for (auto& slot : slots_) {
      int expected = kReady;
      if (!slot.state.compare_exchange_strong(expected, kSending,
                                              std::memory_order_acquire))
        continue;
      std::string json;
      if (slot.data.kind == UiState::Kind::kList)
        json = UiStateToJson(slot.data,
                             names ? names() : std::map<int, std::string>{});
      else
        json = UiStateToJson(slot.data, {});
      // Free the slot before the (possibly slow) send.
      slot.state.store(kFree, std::memory_order_release);
      send(json);
    }
    // Sleep until the next Publish (or Stop). If one happened while we were
    // scanning, seq_ has moved on and this returns at once.
    seq_.wait(seen, std::memory_order_acquire);
    seen = seq_.load(std::memory_order_acquire);
  }
}

void UiStateSender::Stop() {
  stop_.store(true, std::memory_order_release);
  seq_.fetch_add(1, std::memory_order_release);
  seq_.notify_all();
}

}  // namespace SBAudio
