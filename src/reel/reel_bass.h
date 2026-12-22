// The real bass under the surface while casting (Settings > Water: Clear;
// ROADMAP 3 step 2; TECHNICAL 14 "The real bass during the cast"). The game
// shows each now and then as a flat dark shape at one level; here the game's
// own far model of a bass is drawn at the fish's true place, depth and
// heading, from its table in main RAM. Our code (MIT).
#pragma once
#include "core/video/scene_extras.h"
#include <atomic>
#include <cstdint>
#include <vector>

namespace m3 { struct Model3; }

namespace reel {

struct Bass {
    // kept from picture to picture (the scene thread writes it): the last
    // frame a shape was sent, which is how the cast view is known
    struct Seen { std::atomic<uint64_t> frame{0}; };

    // game thread, before the scene is built: the fish as they are now
    void read(const m3::Model3& b);

    // the scene walk (one thread, one walk at a time)
    void begin() const { drawn = have_view = false; pri = -1; count = 0; }
    void viewport(int priority) const { pri = priority; }
    // a display-list node, before it is walked; true: a shape to leave out (the fish are drawn)
    bool node(const m3::SceneExtras::CarNode& n, Seen& seen) const;
    void viewport_done(m3::SceneDraw& d, const Seen& seen) const;   // the fish, at the end of the world's first
    // the scene built: the fish get a viewport of their own, whose fog is the
    // water's colour (each fish takes its share of it by its depth)
    // (under: marked for the water pass, m3::WATER_UNDER)
    void own_viewport(m3::Scene& s, bool under) const;

private:
    struct Fish { float at[3], pitch, yaw; };
    std::vector<Fish> fish;     // empty: no table, and the game's shapes stay
    uint64_t frame = 0;
    // this walk's
    mutable int pri = -1;
    mutable bool drawn = false, have_view = false;
    mutable float view[4][4] = {};   // world -> view
    mutable uint32_t vp = 0, first = 0, count = 0, first_alpha = 0, alpha_count = 0;
    mutable size_t first_instance = 0;
};

} // namespace reel
