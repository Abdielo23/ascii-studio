#pragma once

// Timeline is measured in seconds on the decoded audio playback clock.
namespace ascii::choreography {
inline constexpr float butterfly_in = 1.0f;
inline constexpr float butterfly_color_in = 8.0f;
inline constexpr float butterfly_color_full = 36.0f;
inline constexpr float butterfly_fade = 48.0f;
inline constexpr float butterfly_gone = 57.0f;
inline constexpr float fish_in = 55.0f;
inline constexpr float fish_visible = 64.0f;
// The final minute follows the song's quiet middle passage into its rising
// outro. Every transition is evaluated from the decoded audio clock.
inline constexpr float morph_1 = 145.0f;
inline constexpr float morph_2 = 155.0f;
inline constexpr float morph_3 = 165.0f;
inline constexpr float morph_4 = 175.0f;
inline constexpr float morph_5 = 185.0f;
inline constexpr float morph_multi = 195.0f;
inline constexpr float morph_1_end = 149.0f;
inline constexpr float morph_2_end = 159.0f;
inline constexpr float morph_3_end = 169.0f;
inline constexpr float morph_4_end = 179.0f;
inline constexpr float morph_5_end = 189.0f;
inline constexpr float morph_multi_end = 199.0f;
inline constexpr float fish_cloud = 202.0f;
inline constexpr float stem_form = 210.0f;
inline constexpr float bud_form = 217.0f;
inline constexpr float bloom_start = 217.0f;
inline constexpr float bloom_full = 241.0f;
inline constexpr float message_in = 242.0f;
inline constexpr float message_full = 251.0f;
inline constexpr float music_end = 313.69f;
inline constexpr float darkness = 319.764875f;
inline constexpr float message_letter_fade = 0.50f;
inline constexpr float butterfly_flap_rate = 7.1f;
inline constexpr float butterfly_color_rate = 0.10f;
inline constexpr float fish_body_rate = 2.05f;
inline constexpr float fish_heading_rate = 0.31f;
inline constexpr float fish_vertical_rate = 0.48f;
inline constexpr float fish_tail_rate = 0.72f;
inline constexpr float fish_dorsal_rate = 0.68f;
inline constexpr float fish_anal_rate = 0.65f;
inline constexpr float fish_pectoral_rate = 1.7f;
inline constexpr float fish_shimmer_rate = 2.8f;
inline constexpr float fish_color_rate = 0.075f;
inline constexpr float fish_drift_rate = 0.19f;
inline constexpr float fish_bob_rate = 0.34f;
inline constexpr float camera_drift_rate = 0.12f;
inline constexpr float butterfly_x_drift_rate = 0.58f;
} // namespace ascii::choreography
