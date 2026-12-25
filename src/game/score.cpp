#include "game/score.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace game {

namespace {
// The tune. It leaps up to the fifth, looks around there and comes down by steps to where it began; then it dares the octave.
constexpr const char* kTune = "0 - 3 4 3 - - . 2 3 1 - 0 - - .";
constexpr const char* kTune2 = "0 - 3 5 4 - 3 . 2 1 2 - 0 - - -";
constexpr const char* kUnder = "0+3 - - - - - - . -1+2 - - - 0+3 - - .";
constexpr const char* kUnder2 = "0+3 - - - 1+4 - - - -1+2 - - - 0+3 - - -";
constexpr S kBeds[] = {S::DroneLoop, S::FireLoop, S::WindLoop, S::CricketLoop};

float pitchOf(int step) {
    constexpr int scale[] = {0, 3, 5, 7, 10};       // A minor pentatonic
    return std::pow(2.0f, static_cast<float>(((step + 50) / 5 - 10) * 12 + scale[(step + 50) % 5]) / 12);
}
}  // namespace

float Score::random(float lo, float hi) {
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
    return lo + (hi - lo) * static_cast<float>(rng_ & 0xFFFF) / 65535.0f;
}

void Score::hit(S s, float at, Style y) { sheet_.push_back({at, s, y.gain, y.pan, y.pitch, y.echo, 0}); }

float Score::play(S s, const char* notes, float beat, float at, Style y) {
    std::vector<size_t> last;                       // what sounds now, to be held longer
    for (const char* c = notes; *c;) {
        if (*c == ' ') { ++c; continue; }
        if (*c == '-' && (c[1] == ' ' || !c[1])) {
            for (size_t i : last) sheet_[i].hold += beat * y.legato;
            ++c;
        } else if (*c == '.') {
            last.clear(), ++c;
        } else if (*c == 'x' || *c == 'X') {
            sheet_.push_back({at + random(-0.008f, 0.012f), s, y.gain * (*c == 'X' ? 1.0f : 0.55f) * random(0.88f, 1.0f), y.pan, y.pitch * random(0.985f, 1.015f), y.echo, 0});
            last.clear(), ++c;
        } else {
            last.clear();
            for (float share = 1;; share = 0.8f) {
                char* end = nullptr;
                const long step = std::strtol(c, &end, 10);
                last.push_back(sheet_.size());
                sheet_.push_back({at + random(0, 0.02f), s, y.gain * share * random(0.92f, 1.0f), y.pan, y.pitch * pitchOf(static_cast<int>(step)), y.echo, beat * y.legato});
                c = end > c ? end : c + 1;
                if (*c != '+') break;
                ++c;
            }
        }
        at += beat;
    }
    return at;
}

void Score::verse(int n) {
    sheet_.clear();
    const float at = n ? 0.0f : 2.2f;
    float end = at;
    switch (n % 4) {
        case 0:         // somebody plays, the others hum
            play(S::Men, kUnder, 0.62f, at, {0.20f, 0.2f, 0.5f});
            end = play(S::LongFlute, kTune, 0.62f, at, {0.34f, -0.3f, 0.6f});
            play(S::Men, kUnder2, 0.62f, end + 1.2f, {0.24f, 0.25f, 0.5f});
            play(S::Women, kTune2, 0.62f, end + 1.2f, {0.15f, 0.45f, 0.6f});
            play(S::DrumLow, "X . . x . . . . X . . x . . . .", 0.62f, end + 1.2f, {0.20f, 0.1f, 0.4f});
            end = play(S::LongFlute, kTune2, 0.62f, end + 1.2f, {0.34f, -0.3f, 0.6f});
            break;
        case 1:         // a child strikes the hanging stones
            end = play(S::Ring, "5 . . 3 . . . 7 . . 4 . . . . 2 . . 5 . . . . . 3 . 4 . . 0", 0.55f, at, {0.17f, 0.55f, 0.9f});
            break;
        case 2:         // the men, by themselves
            play(S::GreatDrum, "X . . . . . . . X . . . . . x .", 0.66f, at, {0.32f, 0, 0.6f});
            play(S::DrumLow, "X . . x . . x . X . . x . . x .", 0.66f, at, {0.20f, 0.2f, 0.4f});
            end = play(S::Men, kTune, 0.66f, at, {0.34f, 0.1f, 0.6f});
            play(S::DrumLow, "X . . x . . x . X . . x . . x . X", 0.66f, end, {0.20f, 0.2f, 0.4f});
            play(S::Rattle, ". . x . . . x . . . x . . . x x", 0.66f, end, {0.13f, -0.4f, 0.3f});
            play(S::Women, kUnder2, 0.66f, end, {0.14f, 0.5f, 0.6f});
            end = play(S::Men, kTune2, 0.66f, end, {0.36f, 0.1f, 0.6f});
            break;
        case 3:         // far out in the night
            hit(S::Howl, at + 1, {0.10f, 0.7f, 0.95f, 0.96f});
            hit(S::Howl, at + 3.4f, {0.07f, 0.5f, 0.95f, 1.12f});
            hit(S::Trumpet, at + 11, {0.07f, 0.6f, 0.95f, 0.72f});
            hit(S::Owl, at + 16, {0.12f, 0.8f, 0.8f});
            end = play(S::LongFlute, "3 4 3 2 - . . . 1 2 1 0 - - .", 0.75f, at + 5, {0.20f, -0.4f, 0.8f});
            break;
    }
    over_ = end + (n % 4 == 1 ? 7.0f : 12.0f);
}

void Score::compose(Tableau t) {
    sheet_.clear();
    float a = 0;
    auto boom = [&](float gain) { hit(S::GreatDrum, 0.15f, {gain, 0, 0.7f}); };
    switch (t) {
        case Tableau::Cave:
            drone(0.05f, 0.30f, 0.05f);
            boom(0.55f);
            verse(verse_ = 0);
            return;
        case Tableau::Morning:                      // six people, and a tune as wide as the land
            drone(0.13f, 0, 0.07f);
            boom(0.75f);
            hit(S::Bullroarer, 0.6f, {0.18f, 0.5f, 0.6f, 0.9f});
            play(S::Men, "0+3 - - - -", 0.7f, 0.9f, {0.22f, 0.2f, 0.6f});
            play(S::Men, kUnder, 0.46f, 4.1f, {0.24f, 0.25f, 0.6f});
            a = play(S::LongFlute, kTune, 0.46f, 4.1f, {0.42f, -0.2f, 0.65f});
            play(S::DrumLow, "X . . x . . . . X . . x . . . . X . . x . . x . X . x . X . . .", 0.46f, 4.1f, {0.34f, 0, 0.5f});
            play(S::Women, kTune2, 0.34f, a, {0.20f, 0.45f, 0.6f}), play(S::Men, kUnder2, 0.34f, a, {0.30f, 0.2f, 0.6f});
            play(S::LongFlute, kTune2, 0.34f, a, {0.42f, -0.2f, 0.65f});
            hit(S::Bird0, 3.2f, {0.16f, -0.6f, 0.4f}), hit(S::Bird1, 6.9f, {0.13f, 0.7f, 0.4f}), hit(S::Bird0, 10.3f, {0.12f, 0.3f, 0.4f, 1.1f});
            hit(S::Trumpet, 12.9f, {0.13f, 0.5f, 0.95f, 0.75f});
            break;
        case Tableau::Leaving:                      // the drum is their feet
            drone(0.08f, 0, 0.42f);
            hit(S::Lament, 0.3f, {0.38f, 0, 0.6f, 0.89f});
            play(S::DrumLow, "X . . . x . . . X . . . x . . . X . . . x . . . X . . . x . . . X . . . x . . . X", 0.36f, 1.5f, {0.36f, 0, 0.35f});
            play(S::Rattle, ". . x . . . x . . . x . . . x . . . x . . . x . . . x . . . x . . . x", 0.36f, 1.5f, {0.10f, -0.4f, 0.3f});
            a = play(S::LongFlute, "5 - 4 3 4 - - . 3 2 3 - 1 - - .", 0.40f, 4.3f, {0.34f, -0.25f, 0.7f});
            play(S::LongFlute, "2 1 2 - 0 - - - -", 0.46f, a, {0.32f, -0.25f, 0.7f});
            play(S::Men, "-1+2 - - - 0+3 - - - -", 0.46f, a, {0.26f, 0.2f, 0.6f});
            break;
        case Tableau::Winter:                       // the lights have no sound, but nobody who saw them ever believed it
            drone(0.05f, 0.16f, 0.24f);
            boom(0.40f);
            play(S::Women, "0+3 - - - - . 1+4 - - - - . 2+5 - - - - . 0+3 - - - - -", 0.58f, 1.4f, {0.15f, 0.3f, 0.85f, 1, 1.15f});
            play(S::Ring, "8 . . 5 . 7 . . 10 . . . 7 . 9 . . 5 . . 8 . . . 12 . . 7 . . 10", 0.46f, 2.0f, {0.10f, -0.45f, 0.95f});
            play(S::LongFlute, "3 - 4 3 2 - - . 1 2 0 - - -", 0.52f, 8.0f, {0.22f, -0.2f, 0.8f});
            hit(S::Howl, 6.2f, {0.16f, 0.75f, 0.95f, 0.95f}), hit(S::Howl, 7.9f, {0.10f, 0.6f, 0.95f, 1.13f});
            break;
        case Tableau::Strangers:                    // two notes that do not get on
            drone(0.20f, 0, 0.12f);
            boom(0.8f);
            hit(S::Horn, 0.9f, {0.50f, 0.55f, 0.9f, 0.80f}), hit(S::Horn, 3.9f, {0.42f, -0.6f, 0.9f, 0.848f}), hit(S::Horn, 11.2f, {0.60f, 0.5f, 0.9f, 0.80f});
            hit(S::Bullroarer, 2.0f, {0.34f, 0.4f, 0.5f, 0.75f}), hit(S::Bullroarer, 7.4f, {0.40f, -0.3f, 0.5f, 0.84f});
            play(S::Men, "0 - - - - - - - - - - - - -", 0.42f, 2.6f, {0.24f, 0.4f, 0.6f, 0.5f, 1.0f}), play(S::Men, ". . . 0 - - - - - - - - - -", 0.42f, 2.6f, {0.18f, -0.4f, 0.6f, 0.53f, 1.0f});
            a = play(S::GreatDrum, "X . . . x . . . X . . x . . x .", 0.36f, 3.6f, {0.62f, 0, 0.5f});
            play(S::Drum, ". . . . . . . . . . x . . x . x X . x . X . x . X x . x X x X x", 0.24f, 5.6f, {0.34f, 0.35f, 0.35f});
            a = play(S::GreatDrum, "X . x . X . x x X . x . X x X x X", 0.24f, a, {0.70f, 0, 0.45f});
            hit(S::GreatDrum, a + 0.7f, {0.95f, 0, 0.8f, 0.94f});
            break;
        case Tableau::Hunt: {                       // everybody has a drum, and whoever has none has a throat
            drone(0.14f, 0, 0.08f);
            boom(1.0f);
            hit(S::Trumpet, 1.9f, {0.75f, -0.2f, 0.7f, 0.86f});
            a = 0.8f;
            for (int i = 0; i < 9; ++i) {
                const float on = i < 2 ? 0.6f : 1.0f;
                play(S::DrumLow, "X . x x X . x x", 0.20f, a, {0.62f * on, 0.15f, 0.3f}), play(S::Drum, ". x . X . x X x", 0.20f, a, {0.36f * on, -0.35f, 0.3f});
                if (i > 1) hit(S::GreatDrum, a, {0.75f, 0, 0.45f}), hit(S::Shout, a + 0.8f, {0.42f, i % 2 ? 0.4f : -0.4f, 0.45f, i % 2 ? 1.0f : 0.94f});
                a += 1.6f;
            }
            hit(S::GreatDrum, a, {1.0f, 0, 0.8f, 0.92f});
            float b = play(S::Men, kTune, 0.40f, 4.0f, {0.50f, 0.1f, 0.5f});
            play(S::Women, kTune2, 0.40f, b, {0.30f, 0.4f, 0.5f}), play(S::LongFlute, kTune2, 0.40f, b, {0.34f, -0.4f, 0.5f});
            play(S::Men, kTune2, 0.40f, b, {0.52f, 0.1f, 0.5f});
            hit(S::Trumpet, 7.6f, {0.42f, 0.5f, 0.95f, 0.70f});
            hit(S::Cheer, 10.4f, {0.5f, -0.3f, 0.4f}), hit(S::Cheer, 14.6f, {0.7f, 0.3f, 0.5f, 1.05f});
            break;
        }
        case Tableau::Hands:                        // very quietly, so as not to wake what is on the wall
            drone(0.12f, 0.24f, 0.03f);
            boom(0.45f);
            play(S::Ring, kTune, 0.52f, 1.3f, {0.20f, 0.4f, 0.95f});
            play(S::DrumLow, "X x . . . . X x . . . . X x . . . . X x . . . . X x . . . . X x", 0.42f, 2.4f, {0.22f, 0, 0.5f});
            hit(S::Blow, 3.2f, {0.34f, -0.5f, 0.6f}), hit(S::Blow, 5.3f, {0.30f, -0.4f, 0.6f, 1.06f}), hit(S::Blow, 8.8f, {0.34f, -0.5f, 0.6f, 0.95f}), hit(S::Blow, 12.4f, {0.26f, -0.3f, 0.6f, 1.1f});
            play(S::Men, kTune2, 0.44f, 8.4f, {0.26f, 0.15f, 0.7f}), play(S::Women, kUnder2, 0.44f, 8.4f, {0.15f, 0.5f, 0.7f});
            break;
        case Tableau::GoodLand:                     // now everybody knows it
            drone(0.12f, 0, 0.06f);
            boom(0.9f);
            play(S::Men, kUnder, 0.42f, 1.2f, {0.32f, 0.2f, 0.5f}), play(S::DrumLow, "X . . x X . . x X . . x X . x x", 0.42f, 1.2f, {0.40f, 0, 0.4f});
            a = play(S::LongFlute, kTune, 0.42f, 1.2f, {0.42f, -0.25f, 0.6f});
            for (int i = 0; i < 2; ++i) {
                play(S::DrumLow, "X . . x X . x . X . . x X . x x", 0.42f, a, {0.52f, 0.1f, 0.4f}), play(S::Drum, ". x x . . x x . . x x . . x X X", 0.42f, a, {0.28f, -0.35f, 0.3f});
                play(S::GreatDrum, "X . . . . . . . X . . . . . . .", 0.42f, a, {0.70f, 0, 0.5f}), play(S::Rattle, ". . x . . . x . . . x . . . x .", 0.42f, a, {0.16f, 0.5f, 0.2f});
                play(S::Men, i ? kUnder2 : kTune2, 0.42f, a, {0.46f, 0.2f, 0.5f}), play(S::Women, kTune2, 0.42f, a, {0.32f, 0.45f, 0.5f});
                a = play(S::LongFlute, i ? kTune2 : "5 - 8 9 8 - 5 . 7 6 7 - 5 - - -", 0.42f, a, {0.36f, -0.3f, 0.6f});
            }
            hit(S::GreatDrum, a, {0.9f, 0, 0.7f}), hit(S::Cheer, a - 0.6f, {0.6f, 0, 0.4f});
            hit(S::Bird0, 2.6f, {0.20f, -0.6f, 0.3f}), hit(S::Bird1, 5.1f, {0.18f, 0.6f, 0.3f}), hit(S::Bird1, 9.4f, {0.16f, -0.3f, 0.3f, 1.15f});
            break;
        case Tableau::ColdHearth:                   // one flute, and it does not get to the end
            drone(0, 0, 0.50f);
            play(S::LongFlute, "0 - 3 4 3 - - - . . 2 3 1 - - - - .", 0.66f, 2.4f, {0.30f, -0.1f, 0.85f, 0.75f});
            hit(S::Howl, 13.6f, {0.16f, 0.7f, 0.95f, 0.9f});
            hit(S::Ignite, 0.4f, {0.10f, 0, 0.5f, 0.6f});
            break;
        case Tableau::North:                        // the feet again, but this time they know where they are going
            drone(0.12f, 0, 0.24f);
            hit(S::Horn, 0.4f, {0.34f, 0.5f, 0.9f, 0.89f});
            play(S::DrumLow, "X . . x X . . x X . . x X . . x X . . x X . . x X . . x X . . x X . . x X . . x X", 0.34f, 1.3f, {0.38f, 0, 0.4f});
            play(S::Rattle, ". x . . . x . . . x . . . x . . . x . . . x . . . x . . . x . . . x . . . x", 0.34f, 1.3f, {0.10f, 0.4f, 0.3f});
            a = play(S::LongFlute, kTune, 0.42f, 2.8f, {0.36f, -0.25f, 0.7f});
            play(S::Men, kUnder, 0.42f, 2.8f, {0.24f, 0.2f, 0.6f});
            play(S::LongFlute, kTune2, 0.38f, a, {0.34f, -0.25f, 0.7f}), play(S::Women, kTune2, 0.38f, a, {0.18f, 0.4f, 0.7f});
            break;
        case Tableau::Dark:                         // almost nothing. Somebody breathes, something else breathes
            drone(0.04f, 0.10f, 0.40f);
            boom(0.35f);
            hit(S::Blow, 3.4f, {0.22f, 0.5f, 0.8f, 0.7f}), hit(S::Splash, 9.8f, {0.14f, 0.55f, 0.8f, 0.8f}), hit(S::Blow, 10.6f, {0.26f, 0.5f, 0.8f, 0.65f});
            play(S::Women, "0+3 - - - - - . . 1+4 - - - - - . . 0+3 - - - - - -", 0.62f, 1.8f, {0.14f, 0.3f, 0.85f, 1, 1.1f});
            play(S::LongFlute, "0 - 1 0 - - . . 2 - 1 0 - - -", 0.62f, 5.6f, {0.22f, -0.2f, 0.85f, 0.75f});
            play(S::Ring, "7 . . . . 5 . . . . 4 . . . . . 2 . . . . 0", 0.5f, 2.4f, {0.09f, -0.45f, 0.95f});
            break;
        case Tableau::Sun:                          // it begins with one, and in the end it is all of them
            drone(0.10f, 0.05f, 0.10f);
            hit(S::Ring, 0.3f, {0.24f, 0, 0.95f});
            a = play(S::Women, kTune, 0.50f, 1.0f, {0.24f, 0.35f, 0.8f});
            play(S::DrumLow, ". . . . . . . . X . . . x . . . X . . . x . . . X . . x X . . x", 0.50f, 1.0f, {0.28f, 0, 0.5f});
            for (int i = 0; i < 2; ++i) {
                play(S::Men, i ? kUnder2 : kUnder, 0.42f, a, {0.42f, 0.2f, 0.55f}), play(S::Women, i ? kTune2 : kTune, 0.42f, a, {0.32f, 0.45f, 0.55f});
                play(S::GreatDrum, "X . . . . . . . X . . . . . x .", 0.42f, a, {0.62f, 0, 0.55f}), play(S::DrumLow, "X . . x X . . x X . . x X . x x", 0.42f, a, {0.42f, 0.1f, 0.4f});
                a = play(S::LongFlute, i ? kTune2 : kTune, 0.42f, a, {0.38f, -0.3f, 0.6f});
            }
            hit(S::GreatDrum, a, {0.85f, 0, 0.7f}), hit(S::Cheer, a - 0.4f, {0.55f, 0, 0.4f});
            break;
        case Tableau::Count: drone(0); break;
    }
    over_ = 1e9f;
}

void Score::update(Tableau now, float since, float dt, bool ending) {
    if (now != now_) {
        now_ = now, said_ = 0;
        if (now == Tableau::Count) mixer_.fade(1, 0, 0.5f);
        else mixer_.fade(1, 0, 0), mixer_.fade(1, 1, 0.01f);       // whatever is left of the last one
        mixer_.fade(0, now == Tableau::Count ? 1.0f : 0.0f, 0.6f);     // meanwhile the world holds its breath
        compose(now);
        std::sort(sheet_.begin(), sheet_.end(), [](const Note& a, const Note& b) { return a.at > b.at; });
    }
    if (ending && now != Tableau::Count) sheet_.clear(), mixer_.fade(1, 0, 1.4f), drone(0);

    const float clock = now_ == Tableau::Cave ? since - said_ : since;
    while (!sheet_.empty() && sheet_.back().at <= clock + 0.1f) {
        const Note n = sheet_.back();
        sheet_.pop_back();
        mixer_.play(id_[static_cast<size_t>(n.s)], {n.gain * 1.25f, n.pan, n.pitch, n.echo, std::max(n.at - clock, 0.0f), n.hold, 1});
    }
    if (now_ == Tableau::Cave && !ending && clock > over_) {
        said_ = since;
        verse(++verse_);
        std::sort(sheet_.begin(), sheet_.end(), [](const Note& a, const Note& b) { return a.at > b.at; });
    }
    if ((now_ == Tableau::Cave || now_ == Tableau::Hands) && (drip_ -= dt) < 0) {
        drip_ = random(1.2f, 6.5f);
        mixer_.play(id_[static_cast<size_t>(S::Drip)], {random(0.05f, 0.16f), random(-0.9f, 0.9f), random(0.75f, 1.3f), 0.9f, 0, 0, 1});
    }
    for (size_t i = 0; i < bed_.size(); ++i) {
        const float was = bedNow_[i];
        bedNow_[i] += std::clamp(bed_[i] - was, -dt * 0.5f, dt * 0.16f);
        if (now_ != Tableau::Count || (i == 0 && was > 0)) mixer_.loop(id_[static_cast<size_t>(kBeds[i])], bedNow_[i], i == 1 && now_ == Tableau::Cave ? 0.35f : 0);
    }
}

}  // namespace game
