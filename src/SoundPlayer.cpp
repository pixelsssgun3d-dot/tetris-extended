#include "SoundPlayer.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
const unsigned kSampleRate = 44100;

std::vector<sf::Int16> makeTone(float frequency, float duration)
{
    const std::size_t count = static_cast<std::size_t>(kSampleRate * duration);
    std::vector<sf::Int16> samples(count);
    const float twoPi = 6.28318530718f;

    for (std::size_t i = 0; i < count; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
        // Короткая атака и затухание, чтобы сигнал не щёлкал.
        const float attack = std::min(1.f, t / 0.01f);
        const float release = std::min(1.f, (duration - t) / 0.05f);
        const float envelope = std::max(0.f, attack * release);
        const float value = 0.28f * envelope * std::sin(twoPi * frequency * t);
        samples[i] = static_cast<sf::Int16>(value * 32767.f);
    }
    return samples;
}
} // namespace

SoundPlayer::SoundPlayer()
    : enabled_(false)
{
    const bool lineOk = loadTone(lineBuffer_, 520.f, 0.12f);
    const bool ventOk = loadTone(ventBuffer_, 880.f, 0.18f);
    if (lineOk && ventOk)
    {
        lineSound_.setBuffer(lineBuffer_);
        ventSound_.setBuffer(ventBuffer_);
        enabled_ = true;
    }
}

bool SoundPlayer::loadTone(sf::SoundBuffer& buffer, float frequency, float duration)
{
    const std::vector<sf::Int16> samples = makeTone(frequency, duration);
    return buffer.loadFromSamples(samples.data(),
                                  static_cast<sf::Uint64>(samples.size()),
                                  1, kSampleRate);
}

void SoundPlayer::playLineClear()
{
    if (enabled_)
        lineSound_.play();
}

void SoundPlayer::playVentilation()
{
    if (enabled_)
        ventSound_.play();
}
