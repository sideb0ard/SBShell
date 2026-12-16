#pragma once

#include <vector>

#include "defjams.h"

namespace SBAudio {

enum SoundGrainType {
  Sample,
  Signal,
};

struct SoundGrainParams {
  SoundGrainType grain_type{SoundGrainType::Sample};
  int dur_frames{0};
  int starting_idx{0};
  bool reverse_mode{0};
  int num_channels{0};
  int degrade_by{0};
  double pitch_ratio{1.0};
  std::vector<double> *audio_buffer{nullptr};
  int envelope_shape{0};         // 0=Tukey (flat-top), 1=Hann
  double overlap_fraction{0.2};  // fraction of grain used for attack/release
  double gain{1.0};
  double distortion{0.0};  // 0=off; drives a soft-clip pre-envelope
  // Where the envelope peaks, as a fraction of the grain: 0.5 = symmetric
  // (default), lower = faster attack / longer release (percussive grains).
  double attack_skew{0.5};
};

struct SoundGrain {
  virtual StereoVal Generate() = 0;
  virtual void Initialize(SoundGrainParams) = 0;
  virtual void SetReadIdx(int idx) = 0;
  virtual ~SoundGrain() = default;
  SoundGrainType type{SoundGrainType::Sample};
};

struct SoundGrainSample : public SoundGrain {
  SoundGrainSample() = default;
  ~SoundGrainSample() override = default;

  SoundGrainType grain_type_{SoundGrainType::Sample};

  StereoVal Generate() override;
  void Initialize(SoundGrainParams) override;
  void SetReadIdx(int idx) override;

  int grain_len_frames{0};
  int grain_frame_counter{0};

  int audiobuffer_num_channels{0};

  std::vector<double> *audio_buffer{nullptr};
  double audiobuffer_cur_pos{0};
  double incr{1};
  double pitch_ratio{1.0};

  int degrade_by{0};

  bool active{false};
  bool reverse_mode{false};

  int envelope_shape{0};
  double overlap_fraction{0.2};
  double gain{1.0};
  double distortion{0.0};
  double attack_skew{0.5};
};

}  // namespace SBAudio
