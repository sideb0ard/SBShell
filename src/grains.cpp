#include <audioutils.h>
#include <grains.h>

#include <algorithm>
#include <cmath>
#include <iostream>

namespace {
void check_idx(int *index, int buffer_len) {
  if (buffer_len <= 0) {
    *index = 0;
    return;
  }
  while (*index < 0) *index += buffer_len;
  while (*index >= buffer_len) *index -= buffer_len;
}
}  // namespace

namespace SBAudio {

void SoundGrainSample::Initialize(SoundGrainParams params) {
  if (params.grain_type != type) {
    std::cerr << "Putting DIESEL IN AN UNLEADED!!\n";
    return;
  }

  grain_frame_counter = 0;
  incr = 1;

  audio_buffer = params.audio_buffer;
  audiobuffer_num_channels = params.num_channels;
  degrade_by = params.degrade_by;
  reverse_mode = params.reverse_mode;
  pitch_ratio = params.pitch_ratio;

  grain_len_frames = params.dur_frames;
  envelope_shape = params.envelope_shape;
  overlap_fraction = params.overlap_fraction;
  gain = params.gain;
  distortion = params.distortion;
  attack_skew = std::max(0.01, std::min(0.99, params.attack_skew));
  audiobuffer_cur_pos = params.starting_idx;
  if (reverse_mode) {
    // Start on the last frame's first channel; "- 1" landed on the right
    // channel of a stereo buffer and swapped L/R for the whole grain.
    audiobuffer_cur_pos = params.starting_idx +
                          ((grain_len_frames - 1) * audiobuffer_num_channels);
    incr = -1.0;
  }

  active = true;
}

void SoundGrainSample::SetReadIdx(int idx) {
  audiobuffer_cur_pos = idx;
}

StereoVal SoundGrainSample::Generate() {
  StereoVal out = {0., 0.};
  if (!active) return out;

  if (degrade_by > 0) {
    if (rand() % 100 < degrade_by) return out;
  }

  int buf_size = audio_buffer->size();
  int idx0 = (int)audiobuffer_cur_pos;
  check_idx(&idx0, audio_buffer->size());
  int idx0_right = idx0 + 1;
  check_idx(&idx0_right, buf_size);
  int idx1 = idx0 + audiobuffer_num_channels;
  check_idx(&idx1, audio_buffer->size());
  int idx1_right = idx1 + 1;
  check_idx(&idx1_right, buf_size);
  float frac = (float)(audiobuffer_cur_pos - std::floor(audiobuffer_cur_pos));

  out.left =
      (*audio_buffer)[idx0] * (1.0f - frac) + (*audio_buffer)[idx1] * frac;
  if (audiobuffer_num_channels == 1) {
    out.right = out.left;
  } else {
    out.right = (*audio_buffer)[idx0_right] * (1.0f - frac) +
                (*audio_buffer)[idx1_right] * frac;
  }

  audiobuffer_cur_pos += (incr * pitch_ratio * audiobuffer_num_channels);
  grain_frame_counter++;

  if (grain_frame_counter > grain_len_frames) {
    active = false;
  }

  // Soft-clip distortion pre-envelope (drive = 1..10)
  if (distortion > 0.0) {
    double drive = 1.0 + distortion * 9.0;
    out.left = out.left * drive / (1.0 + std::abs(out.left * drive));
    out.right = out.right * drive / (1.0 + std::abs(out.right * drive));
  }

  // Per-grain amplitude envelope × gain
  if (grain_len_frames > 0) {
    double t = static_cast<double>(grain_frame_counter) / grain_len_frames;
    double env = 1.0;
    if (envelope_shape == 1) {
      if (attack_skew == 0.5) {
        env = 0.5 * (1.0 - std::cos(2.0 * M_PI * t));
      } else if (t < attack_skew) {
        env = 0.5 * (1.0 - std::cos(M_PI * t / attack_skew));
      } else {
        env = 0.5 *
              (1.0 + std::cos(M_PI * (t - attack_skew) / (1.0 - attack_skew)));
      }
    } else {
      double f = (overlap_fraction > 0.0) ? overlap_fraction : 0.0;
      // Split the 2f of ramp time between attack and release by the skew;
      // at the default 0.5 both are f, as before.
      double fa = 2.0 * f * attack_skew;
      double fr = 2.0 * f * (1.0 - attack_skew);
      if (fa > 0.0 && t < fa) {
        env = 0.5 * (1.0 - std::cos(M_PI * t / fa));
      } else if (fr > 0.0 && t > 1.0 - fr) {
        env = 0.5 * (1.0 + std::cos(M_PI * (t - (1.0 - fr)) / fr));
      }
    }
    out.left *= env * gain;
    out.right *= env * gain;
  }

  return out;
}

}  // namespace SBAudio
