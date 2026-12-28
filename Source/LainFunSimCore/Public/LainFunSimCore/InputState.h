#pragma once

#include "LainFunSimCore/MathTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

namespace lainfun {

// Device-agnostic single-tick input frame produced by:
// - 1P PC Keyboard (WASD + J/K/L/I + Shift/Space/E/Q/T)
// - 2P Split Keyboard (Arrows + Numpad)
// - Modern eFootball 2027 Gamepad (LStick + R2/L2/R1/L1 + Face buttons)
struct LAINFUNSIMCORE_API PlayerInputFrame {
    float moveX = 0.0f;           // [-1, 1] (-X left, +X right)
    float moveY = 0.0f;           // [-1, 1] (-Y up/far touchline, +Y down/near touchline)
    bool isDigitalInput = true;   // true for PC keyboard (enables 3-gear speed + smooth steer)

    float sprintValue = 0.0f;     // [0, 1] analog R2 trigger or 1.0 when Shift held
    bool sprintDoubleTap = false; // triggers knock-on push while dribbling
    bool finesseHeld = false;     // E / R1: finesse dribble, finesse shot, 2nd-man press
    bool matchUpShieldHeld = false; // Space / L2: Match-up off-ball, Shield on-ball
    bool superCancelHeld = false; // Shift+E / R1+R2: instant rail break & charge cancel

    bool passShortHeld = false;   // J / X(A): Ground pass / Standing press
    bool passShortReleased = false;
    bool throughHeld = false;     // I / Triangle(Y): Through pass / Hold GK rush
    bool throughReleased = false;
    bool loftedHeld = false;      // L / Circle(B): Lofted pass / Slide tackle
    bool loftedReleased = false;
    bool shootHeld = false;       // K / Square(X): Shoot / Dynamic Volley / Clear
    bool shootReleased = false;

    bool switchCursorPressed = false; // Q / L1
    bool offsideTrapPressed = false;  // T / D-Pad

    Vec2 MoveVec() const {
        Vec2 v{moveX, moveY};
        const float len = v.Length();
        return (len > 1.0f) ? (v / len) : v;
    }

    bool HasMoveInput() const {
        return (moveX * moveX + moveY * moveY) > 0.02f;
    }
};

}  // namespace lainfun
