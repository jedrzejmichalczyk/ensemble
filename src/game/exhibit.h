// For a museum or a gallery. Left alone, the title gives way to one great moment after the other and comes back at the end,
// or as soon as somebody touches it. A valley whose player has walked away is given up for the title too.
#pragma once
#include "game/show.h"
#include <SDL3/SDL_mouse.h>
#include <iterator>

namespace game {

struct Exhibit {
    static constexpr Tableau kOrder[] = {Tableau::Morning, Tableau::Hands, Tableau::Hunt, Tableau::Strangers, Tableau::Winter,
                                         Tableau::ColdHearth, Tableau::Leaving, Tableau::North, Tableau::Dark, Tableau::Sun, Tableau::GoodLand, Tableau::Cave};
    static constexpr float kGone = 5;                   // so many times as patient while somebody plays: they may be thinking
    bool on = false;
    float patience = 40, idle = 0;                      // seconds
    size_t next = 0;
    Tableau shown = Tableau::Count;

    void touched(Show& show, bool atTitle) {
        idle = 0;
        if (!on) return;
        SDL_ShowCursor();
        if (atTitle && show.speaking()) next = 0, show.then(Tableau::Cave);
    }

    // Call it every frame. True: nobody is playing this valley any more.
    bool update(Show& show, bool atTitle, float dt) {
        if (!on) return false;
        if (!atTitle) {
            if (show.on() || (idle += dt) < patience * kGone) return false;
            idle = 0;
            return true;
        }
        if (show.onTitle()) {
            shown = Tableau::Cave, next = 0;
            if ((idle += dt) < patience) return false;
            SDL_HideCursor();
            show.leave();
        } else {
            idle = 0;
            if (show.showing() == shown || show.showing() == Tableau::Count) return false;
        }
        shown = show.showing();                         // a new picture: say already what follows it
        show.then(kOrder[next]);
        next = (next + 1) % std::size(kOrder);
        return false;
    }
};

}  // namespace game
