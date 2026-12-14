#pragma once
#include "core/model.h"
namespace unweave::view {
// Editor UI: X=width, Y=depth, Z=height. Saved data remains engine Y-up.
struct EditorCoordinates {
    static constexpr Point3D display(Point3D engine){return {engine.x,engine.z,engine.y};}
    static constexpr Point3D engine(Point3D display){return {display.x,display.z,display.y};}
};
}
