#pragma once

#include "SecondarySimulation.hpp"

namespace cocos2d {
class CCNode;
}

namespace gddual {

/// Cocos2d overlay bridge for the independent simulation pair.
/// The caller supplies decoded Geometry Dash object strings; this class does
/// not pretend to decode the game's compressed level format.
class SecondaryRenderBridge {
public:
    static bool install();
    static bool loadDecodedLevels(std::string_view originalLevel,
                                  std::string_view cloneLevel);
    static void setJumpHeld(bool held);
    static void reset();
    static bool isReady();
};

} // namespace gddual
