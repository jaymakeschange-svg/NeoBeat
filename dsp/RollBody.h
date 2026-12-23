// NeoBeat — a ringing object, as Friction Stretch's roll and Bounce Delay's surface use one: its strongest partials.
#pragma once

#include <array>

namespace nb
{
// Hz, how strong, how fast they die (1/s). Without any it is a cardboard tube.
struct RollBody
{
    static constexpr int kMost = 24;
    int count = 6;
    std::array<float, kMost> hz { 212.0f, 468.0f, 797.0f, 1180.0f, 1710.0f, 2440.0f }, level { 0.8f, 1.0f, 0.62f, 0.4f, 0.26f, 0.17f }, fall { 26.0f, 38.0f, 55.0f, 80.0f, 120.0f, 170.0f };
};
} // namespace nb
