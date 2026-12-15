#pragma once
#include <SFML/Audio.hpp>

// Короткие синтезированные сигналы для двух ключевых событий игры.
// Звук не должен сопровождать каждое действие: только очистку линий
// и «проветривание» стакана.
class SoundPlayer
{
public:
    SoundPlayer();

    void playLineClear();
    void playVentilation();
    bool enabled() const { return enabled_; }

private:
    static bool loadTone(sf::SoundBuffer& buffer, float frequency, float duration);

    sf::SoundBuffer lineBuffer_;
    sf::SoundBuffer ventBuffer_;
    sf::Sound lineSound_;
    sf::Sound ventSound_;
    bool enabled_;
};
