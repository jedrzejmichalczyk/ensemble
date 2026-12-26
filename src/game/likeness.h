// Portraits. Whoever is chosen sits at the bottom of the screen: alive, close by, in the light of the hour and before the land as it is
// today, and what they have been through shows in their face. The others of the tribe have a small one each; now and then one of those comes to life for a moment.
// Nothing here touches the game, and nothing here touches the valley: the sitters are drawn a second time, on a stage of their own.
#pragma once
#include <functional>
#include <memory>
#include <span>
#include <vector>
#include "game/scene.h"

namespace game {

class Likeness {
public:
    explicit Likeness(const Models& m);
    ~Likeness();
    // Lays out this frame's portraits. who: the one in the large picture, `size` pixels of it. faces: everybody whose small face the
    // interface shows; two or three of them are painted in every frame. valley: the picture whose light they sit in.
    void paint(const sim::World& w, const Scene& scene, const DrawList& valley, const ViewState& view, sim::Id who, glm::ivec2 size,
               std::span<const sim::Id> faces, float alpha, float dt);
    std::span<const Sitting> sittings() const;      // for the renderer
    std::function<void(sim::Entity&)> disguise;     // studio: makes somebody else of whoever sits for the large one
    float turned = 0;                               // ... and looks at them from this far round
    int haste = 1;                                  // so many small faces a frame while some have none yet
    int faceOf(sim::Id who) const;                  // where the small face lies on the sheet, -1 if it has not been painted yet

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace game
