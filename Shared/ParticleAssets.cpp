// Original PC particle parameters; see doc/Rendering.md in OpenNFS.
#include "ParticleAssets.h"
#include "FSH/FshArchive.h"
#include <cstdio>

namespace LibOpenNFS::Shared {
    namespace {
        std::array<ParticleDefinition, 16> HighStakesDefinitions() {
            return {{
                {},
                { // Snow (1): original SP01/SN01.
                    .count=1, .lifetime=64, .interval=0,
                    .speedScale=30.f, .lift=3.f, .sideSpeed=2.5f, .outwardSpeed=3.5f, .velocityVariation=0.2f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.025f, .turbulenceGrowth=0.0234375f, .gravity=-0.3125f,
                    .spin=0.1f, .velocityInheritance=0.5f, .damping=0.9f, .oscillate=false,
                    .size=0.7f, .growth=-0.5f, .sizeVariation=0.5f,
                    .colour=0x80ffffff, .colourFade=0x20000000, .colourVariation=0x00000000, .additive=false
                },
                { // Dust (2): original SP02/SN02.
                    .count=1, .lifetime=128, .interval=1,
                    .speedScale=30.f, .lift=3.1f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.1f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.046875f, .gravity=0.f,
                    .spin=0.5f, .velocityInheritance=0.5f, .damping=0.8f, .oscillate=false,
                    .size=0.75f, .growth=3.f, .sizeVariation=0.5f,
                    .colour=0x7fdfdfdf, .colourFade=0x7f000000, .colourVariation=0x00000000, .additive=false
                },
                { // Sparks (3): original SP03/SN03.
                    .count=30, .lifetime=16, .interval=0,
                    .speedScale=30.f, .lift=2.f, .sideSpeed=5.f, .outwardSpeed=2.f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.02f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.03125f, .gravity=-0.25f,
                    .spin=0.f, .velocityInheritance=0.5f, .damping=1.f, .oscillate=false,
                    .size=0.01f, .growth=0.f, .sizeVariation=0.f,
                    .colour=0xffffffff, .colourFade=0xff00c6ff, .colourVariation=0x00000000, .additive=true
                },
                { // Gravel (4): original SP04/SN04.
                    .count=5, .lifetime=64, .interval=0,
                    .speedScale=30.f, .lift=3.5f, .sideSpeed=2.5f, .outwardSpeed=3.5f, .velocityVariation=1.f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.025f, .turbulenceGrowth=0.0234375f, .gravity=-0.1875f,
                    .spin=0.4f, .velocityInheritance=0.1f, .damping=0.95f, .oscillate=false,
                    .size=0.3f, .growth=0.1f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0x00000000, .colourVariation=0x00000000, .additive=false
                },
                { // Grass (5): original SP05/SN05.
                    .count=1, .lifetime=64, .interval=0,
                    .speedScale=30.f, .lift=3.5f, .sideSpeed=2.5f, .outwardSpeed=3.5f, .velocityVariation=0.2f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.025f, .turbulenceGrowth=0.0234375f, .gravity=-0.15625f,
                    .spin=0.25f, .velocityInheritance=0.3f, .damping=0.9f, .oscillate=false,
                    .size=0.5f, .growth=0.25f, .sizeVariation=0.1f,
                    .colour=0xe4ffffff, .colourFade=0x00000000, .colourVariation=0x00000000, .additive=false
                },
                { // Tyre smoke (6): original SP06/SN06.
                    .count=1, .lifetime=256, .interval=3,
                    .speedScale=0.f, .lift=1.5f, .sideSpeed=0.5f, .outwardSpeed=0.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.f, .turbulenceSpeed=0.f, .turbulenceGrowth=0.f, .gravity=0.f,
                    .spin=0.1f, .velocityInheritance=0.5f, .damping=0.95f, .oscillate=false,
                    .size=0.75f, .growth=2.5f, .sizeVariation=0.5f,
                    .colour=0x7fffffff, .colourFade=0x7f404040, .colourVariation=0x00000000, .additive=false
                },
                { // Flame (7): original SP07/SN07.
                    .count=1, .lifetime=8, .interval=0,
                    .speedScale=0.f, .lift=5.f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.1f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.046875f, .gravity=0.f,
                    .spin=0.3f, .velocityInheritance=0.5f, .damping=1.f, .oscillate=false,
                    .size=0.5f, .growth=2.f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff007fff, .colourVariation=0x00000000, .additive=true
                },
                { // Flame (8): original SP08/SN08.
                    .count=1, .lifetime=56, .interval=2,
                    .speedScale=0.f, .lift=5.f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.1f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.046875f, .gravity=0.f,
                    .spin=0.2f, .velocityInheritance=0.5f, .damping=0.95f, .oscillate=false,
                    .size=0.5f, .growth=3.f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff007f7f, .colourVariation=0x00000000, .additive=true
                },
                { // Ring (9): original SP09/SN09.
                    .count=1, .lifetime=64, .interval=2,
                    .speedScale=0.f, .lift=5.f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.f, .turbulenceSpeed=0.f, .turbulenceGrowth=0.f, .gravity=0.f,
                    .spin=0.2f, .velocityInheritance=0.5f, .damping=0.95f, .oscillate=false,
                    .size=0.5f, .growth=3.f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff000000, .colourVariation=0x00000000, .additive=false
                },
                { // Water spray (10): original SP10/SN10.
                    .count=1, .lifetime=32, .interval=1,
                    .speedScale=50.f, .lift=3.1f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.06f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.053125f, .gravity=-0.15625f,
                    .spin=0.5f, .velocityInheritance=0.9f, .damping=0.9f, .oscillate=false,
                    .size=0.75f, .growth=4.f, .sizeVariation=0.5f,
                    .colour=0x7fffffff, .colourFade=0x7f000000, .colourVariation=0x00000000, .additive=false
                },
                { // Mud (11): original SP11/SN11.
                    .count=1, .lifetime=64, .interval=0,
                    .speedScale=30.f, .lift=3.f, .sideSpeed=2.5f, .outwardSpeed=3.5f, .velocityVariation=0.2f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.025f, .turbulenceGrowth=0.0234375f, .gravity=-0.15625f,
                    .spin=0.2f, .velocityInheritance=0.5f, .damping=0.8f, .oscillate=false,
                    .size=0.7f, .growth=-0.5f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff000000, .colourVariation=0x00000000, .additive=false
                },
                { // Leaves (12): original SP12/SN12.
                    .count=2, .lifetime=128, .interval=2,
                    .speedScale=15.f, .lift=2.1f, .sideSpeed=0.f, .outwardSpeed=2.5f, .velocityVariation=2.f,
                    .turbulenceTurns=0.2f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.015625f, .gravity=-0.05625f,
                    .spin=0.1f, .velocityInheritance=1.f, .damping=0.95f, .oscillate=true,
                    .size=0.25f, .growth=0.f, .sizeVariation=0.25f,
                    .colour=0xffffffff, .colourFade=0x00000000, .colourVariation=0x00007fff, .additive=false
                },
                { // Arc (13): original SP13/SN13.
                    .count=3, .lifetime=128, .interval=0,
                    .speedScale=0.f, .lift=4.1f, .sideSpeed=0.f, .outwardSpeed=5.5f, .velocityVariation=2.f,
                    .turbulenceTurns=0.2f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.015625f, .gravity=-0.30625f,
                    .spin=0.1f, .velocityInheritance=1.f, .damping=0.95f, .oscillate=false,
                    .size=0.6f, .growth=0.f, .sizeVariation=0.25f,
                    .colour=0xffffffff, .colourFade=0x00000000, .colourVariation=0x00000000, .additive=false
                },
                { // Sparks (14): original SP14/SN14.
                    .count=15, .lifetime=128, .interval=0,
                    .speedScale=0.f, .lift=4.1f, .sideSpeed=0.f, .outwardSpeed=5.5f, .velocityVariation=2.f,
                    .turbulenceTurns=0.2f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.015625f, .gravity=-0.30625f,
                    .spin=0.1f, .velocityInheritance=1.f, .damping=0.95f, .oscillate=false,
                    .size=0.1f, .growth=0.f, .sizeVariation=0.25f,
                    .colour=0xffffffff, .colourFade=0x00000000, .colourVariation=0x3f3f3f3f, .additive=false
                },
                { // Smoke (15): original SP15/SN15.
                    .count=1, .lifetime=128, .interval=3,
                    .speedScale=0.f, .lift=1.5f, .sideSpeed=-3.5f, .outwardSpeed=0.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.f, .turbulenceSpeed=0.f, .turbulenceGrowth=0.f, .gravity=0.f,
                    .spin=0.1f, .velocityInheritance=0.5f, .damping=0.95f, .oscillate=false,
                    .size=0.5f, .growth=2.f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff000000, .colourVariation=0x00000000, .additive=false
                },
            }};
        }
        std::array<std::array<SurfaceParticleRule, 16>, 3> HighStakesSurfaces() {
            return {{
                {{
                    {0.f, 0.f, 0.f, 0, false}, // Surface 0
                    {0.f, 0.f, 0.f, 0, true}, // Surface 1
                    {0.f, 5.f, 20.f, 4, false}, // Surface 2
                    {0.f, 0.f, 0.f, 5, false}, // Surface 3
                    {1.f, 5.f, 20.f, 12, true}, // Surface 4
                    {0.f, 3.f, 20.f, 2, false}, // Surface 5
                    {0.f, 5.f, 20.f, 10, false}, // Surface 6
                    {0.f, 0.f, 0.f, 0, true}, // Surface 7
                    {0.f, 0.f, 0.f, 0, false}, // Surface 8
                    {0.f, 8.f, 20.f, 1, false}, // Surface 9
                    {0.f, 0.f, 0.f, 0, true}, // Surface 10
                    {1.f, 5.f, 20.f, 12, true}, // Surface 11
                    {0.f, 0.f, 0.f, 0, true}, // Surface 12
                    {0.f, 3.f, 20.f, 2, false}, // Surface 13
                    {0.f, 0.f, 0.f, 0, false}, // Surface 14
                    {0.f, 8.f, 20.f, 1, false}, // Surface 15
                }},
                {{
                    {0.f, 0.f, 0.f, 0, false}, // Surface 0
                    {0.f, 5.f, 20.f, 10, false}, // Surface 1
                    {0.f, 5.f, 20.f, 11, false}, // Surface 2
                    {0.f, 0.f, 0.f, 11, false}, // Surface 3
                    {0.f, 5.f, 20.f, 10, false}, // Surface 4
                    {0.f, 0.f, 0.f, 11, false}, // Surface 5
                    {0.f, 5.f, 20.f, 10, false}, // Surface 6
                    {0.f, 5.f, 20.f, 10, false}, // Surface 7
                    {0.f, 0.f, 0.f, 0, false}, // Surface 8
                    {0.f, 8.f, 20.f, 1, false}, // Surface 9
                    {0.f, 5.f, 20.f, 10, false}, // Surface 10
                    {0.f, 5.f, 20.f, 10, false}, // Surface 11
                    {0.f, 5.f, 20.f, 10, false}, // Surface 12
                    {0.f, 0.f, 0.f, 11, false}, // Surface 13
                    {0.f, 0.f, 0.f, 0, false}, // Surface 14
                    {0.f, 8.f, 20.f, 1, false}, // Surface 15
                }},
                {{
                    {0.f, 0.f, 0.f, 0, false}, // Surface 0
                    {0.f, 5.f, 20.f, 10, false}, // Surface 1
                    {0.f, 5.f, 20.f, 11, false}, // Surface 2
                    {0.f, 0.f, 0.f, 11, false}, // Surface 3
                    {0.f, 5.f, 20.f, 10, false}, // Surface 4
                    {0.f, 0.f, 0.f, 11, false}, // Surface 5
                    {0.f, 5.f, 20.f, 10, false}, // Surface 6
                    {0.f, 5.f, 20.f, 10, false}, // Surface 7
                    {0.f, 0.f, 0.f, 0, false}, // Surface 8
                    {0.f, 8.f, 20.f, 1, false}, // Surface 9
                    {0.f, 5.f, 20.f, 10, false}, // Surface 10
                    {0.f, 5.f, 20.f, 10, false}, // Surface 11
                    {0.f, 5.f, 20.f, 10, false}, // Surface 12
                    {0.f, 0.f, 0.f, 11, false}, // Surface 13
                    {0.f, 0.f, 0.f, 0, false}, // Surface 14
                    {0.f, 8.f, 20.f, 1, false}, // Surface 15
                }},
            }};
        }
        std::array<ParticleDefinition, 16> HotPursuitDefinitions() {
            return {{
                {},
                { // Snow (1): original SP01/SN01.
                    .count=1, .lifetime=64, .interval=0,
                    .speedScale=30.f, .lift=3.f, .sideSpeed=2.5f, .outwardSpeed=3.5f, .velocityVariation=0.2f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.025f, .turbulenceGrowth=0.0234375f, .gravity=-0.3125f,
                    .spin=0.1f, .velocityInheritance=0.5f, .damping=0.9f, .oscillate=false,
                    .size=0.7f, .growth=-0.5f, .sizeVariation=0.5f,
                    .colour=0x80ffffff, .colourFade=0x20000000, .colourVariation=0x00000000, .additive=false
                },
                { // Dust (2): original SP02/SN02.
                    .count=1, .lifetime=128, .interval=1,
                    .speedScale=30.f, .lift=3.1f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.046875f, .gravity=0.f,
                    .spin=0.5f, .velocityInheritance=0.5f, .damping=0.8f, .oscillate=false,
                    .size=0.75f, .growth=3.f, .sizeVariation=0.5f,
                    .colour=0x7fdfdfdf, .colourFade=0x7f000000, .colourVariation=0x00000000, .additive=false
                },
                { // Sparks (3): original SP03/SN03.
                    .count=30, .lifetime=16, .interval=0,
                    .speedScale=30.f, .lift=2.f, .sideSpeed=5.f, .outwardSpeed=2.f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.02f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.03125f, .gravity=-0.25f,
                    .spin=0.f, .velocityInheritance=0.5f, .damping=1.f, .oscillate=false,
                    .size=0.01f, .growth=0.f, .sizeVariation=0.f,
                    .colour=0xffffffff, .colourFade=0xff00c6ff, .colourVariation=0x00000000, .additive=true
                },
                { // Gravel (4): original SP04/SN04.
                    .count=5, .lifetime=64, .interval=0,
                    .speedScale=30.f, .lift=3.5f, .sideSpeed=2.5f, .outwardSpeed=3.5f, .velocityVariation=1.f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.025f, .turbulenceGrowth=0.0234375f, .gravity=-0.1875f,
                    .spin=0.4f, .velocityInheritance=0.1f, .damping=0.95f, .oscillate=false,
                    .size=0.3f, .growth=0.1f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0x00000000, .colourVariation=0x00000000, .additive=false
                },
                { // Grass (5): original SP05/SN05.
                    .count=1, .lifetime=64, .interval=0,
                    .speedScale=30.f, .lift=3.5f, .sideSpeed=2.5f, .outwardSpeed=3.5f, .velocityVariation=0.2f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.025f, .turbulenceGrowth=0.0234375f, .gravity=-0.15625f,
                    .spin=0.25f, .velocityInheritance=0.3f, .damping=0.9f, .oscillate=false,
                    .size=0.5f, .growth=0.25f, .sizeVariation=0.1f,
                    .colour=0xe4ffffff, .colourFade=0x00000000, .colourVariation=0x00000000, .additive=false
                },
                { // Tyre smoke (6): original SP06/SN06.
                    .count=1, .lifetime=256, .interval=3,
                    .speedScale=0.f, .lift=1.5f, .sideSpeed=0.5f, .outwardSpeed=0.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.f, .turbulenceSpeed=0.f, .turbulenceGrowth=0.f, .gravity=0.f,
                    .spin=0.1f, .velocityInheritance=0.5f, .damping=0.95f, .oscillate=false,
                    .size=0.75f, .growth=2.5f, .sizeVariation=0.5f,
                    .colour=0x7fffffff, .colourFade=0x7f404040, .colourVariation=0x00000000, .additive=false
                },
                { // Flame (7): original SP07/SN07.
                    .count=1, .lifetime=8, .interval=0,
                    .speedScale=0.f, .lift=5.f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.1f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.046875f, .gravity=0.f,
                    .spin=0.3f, .velocityInheritance=0.5f, .damping=1.f, .oscillate=false,
                    .size=0.5f, .growth=2.f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff007fff, .colourVariation=0x00000000, .additive=true
                },
                { // Flame (8): original SP08/SN08.
                    .count=1, .lifetime=56, .interval=2,
                    .speedScale=0.f, .lift=5.f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.1f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.046875f, .gravity=0.f,
                    .spin=0.2f, .velocityInheritance=0.5f, .damping=0.95f, .oscillate=false,
                    .size=0.5f, .growth=3.f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff007f7f, .colourVariation=0x00000000, .additive=true
                },
                { // Ring (9): original SP09/SN09.
                    .count=1, .lifetime=64, .interval=2,
                    .speedScale=0.f, .lift=5.f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.f, .turbulenceSpeed=0.f, .turbulenceGrowth=0.f, .gravity=0.f,
                    .spin=0.2f, .velocityInheritance=0.5f, .damping=0.95f, .oscillate=false,
                    .size=0.5f, .growth=3.f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff000000, .colourVariation=0x00000000, .additive=false
                },
                { // Water spray (10): original SP10/SN10.
                    .count=1, .lifetime=32, .interval=1,
                    .speedScale=50.f, .lift=3.1f, .sideSpeed=2.f, .outwardSpeed=3.5f, .velocityVariation=0.5f,
                    .turbulenceTurns=0.06f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.053125f, .gravity=-0.15625f,
                    .spin=0.5f, .velocityInheritance=0.9f, .damping=0.9f, .oscillate=false,
                    .size=0.75f, .growth=4.f, .sizeVariation=0.5f,
                    .colour=0x7fffffff, .colourFade=0x7f000000, .colourVariation=0x00000000, .additive=false
                },
                { // Mud (11): original SP11/SN11.
                    .count=1, .lifetime=64, .interval=0,
                    .speedScale=30.f, .lift=3.f, .sideSpeed=2.5f, .outwardSpeed=3.5f, .velocityVariation=0.2f,
                    .turbulenceTurns=0.05f, .turbulenceSpeed=0.025f, .turbulenceGrowth=0.0234375f, .gravity=-0.15625f,
                    .spin=0.2f, .velocityInheritance=0.5f, .damping=0.8f, .oscillate=false,
                    .size=0.7f, .growth=-0.5f, .sizeVariation=0.5f,
                    .colour=0xffffffff, .colourFade=0xff000000, .colourVariation=0x00000000, .additive=false
                },
                { // Leaves (12): original SP12/SN12.
                    .count=2, .lifetime=128, .interval=2,
                    .speedScale=15.f, .lift=2.1f, .sideSpeed=0.f, .outwardSpeed=2.5f, .velocityVariation=2.f,
                    .turbulenceTurns=0.2f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.015625f, .gravity=-0.05625f,
                    .spin=0.1f, .velocityInheritance=1.f, .damping=0.95f, .oscillate=true,
                    .size=0.25f, .growth=0.f, .sizeVariation=0.25f,
                    .colour=0xffffffff, .colourFade=0x00000000, .colourVariation=0x00007fff, .additive=false
                },
                { // Arc (13): original SP13/SN13.
                    .count=3, .lifetime=128, .interval=0,
                    .speedScale=0.f, .lift=4.1f, .sideSpeed=0.f, .outwardSpeed=5.5f, .velocityVariation=2.f,
                    .turbulenceTurns=0.2f, .turbulenceSpeed=0.05f, .turbulenceGrowth=0.015625f, .gravity=-0.30625f,
                    .spin=0.1f, .velocityInheritance=1.f, .damping=0.95f, .oscillate=false,
                    .size=0.6f, .growth=0.f, .sizeVariation=0.25f,
                    .colour=0xffffffff, .colourFade=0x00000000, .colourVariation=0x00000000, .additive=false
                },
            }};
        }
        std::array<std::array<SurfaceParticleRule, 16>, 3> HotPursuitSurfaces() {
            return {{
                {{
                    {0.f, 0.f, 0.f, 0, false}, // Surface 0
                    {0.f, 0.f, 0.f, 0, true}, // Surface 1
                    {0.f, 5.f, 20.f, 4, false}, // Surface 2
                    {0.f, 0.f, 0.f, 5, false}, // Surface 3
                    {10.f, 5.f, 20.f, 12, true}, // Surface 4
                    {0.f, 3.f, 20.f, 2, false}, // Surface 5
                    {0.f, 5.f, 20.f, 10, false}, // Surface 6
                    {0.f, 0.f, 0.f, 0, true}, // Surface 7
                    {0.f, 0.f, 0.f, 0, false}, // Surface 8
                    {0.f, 8.f, 20.f, 1, false}, // Surface 9
                    {0.f, 0.f, 0.f, 0, true}, // Surface 10
                    {10.f, 5.f, 20.f, 12, true}, // Surface 11
                    {0.f, 0.f, 0.f, 0, true}, // Surface 12
                    {0.f, 3.f, 20.f, 2, false}, // Surface 13
                    {0.f, 0.f, 0.f, 0, false}, // Surface 14
                    {0.f, 8.f, 20.f, 1, false}, // Surface 15
                }},
                {{
                    {0.f, 0.f, 0.f, 0, false}, // Surface 0
                    {0.f, 5.f, 20.f, 10, false}, // Surface 1
                    {0.f, 5.f, 20.f, 11, false}, // Surface 2
                    {0.f, 0.f, 0.f, 11, false}, // Surface 3
                    {0.f, 5.f, 20.f, 10, false}, // Surface 4
                    {0.f, 0.f, 0.f, 11, false}, // Surface 5
                    {0.f, 5.f, 20.f, 10, false}, // Surface 6
                    {0.f, 5.f, 20.f, 10, false}, // Surface 7
                    {0.f, 0.f, 0.f, 0, false}, // Surface 8
                    {0.f, 8.f, 20.f, 1, false}, // Surface 9
                    {0.f, 5.f, 20.f, 10, false}, // Surface 10
                    {0.f, 5.f, 20.f, 10, false}, // Surface 11
                    {0.f, 5.f, 20.f, 10, false}, // Surface 12
                    {0.f, 0.f, 0.f, 11, false}, // Surface 13
                    {0.f, 0.f, 0.f, 0, false}, // Surface 14
                    {0.f, 8.f, 20.f, 1, false}, // Surface 15
                }},
                {{
                    {0.f, 0.f, 0.f, 0, false}, // Surface 0
                    {0.f, 5.f, 20.f, 10, false}, // Surface 1
                    {0.f, 5.f, 20.f, 11, false}, // Surface 2
                    {0.f, 0.f, 0.f, 11, false}, // Surface 3
                    {0.f, 5.f, 20.f, 10, false}, // Surface 4
                    {0.f, 0.f, 0.f, 11, false}, // Surface 5
                    {0.f, 5.f, 20.f, 10, false}, // Surface 6
                    {0.f, 5.f, 20.f, 10, false}, // Surface 7
                    {0.f, 0.f, 0.f, 0, false}, // Surface 8
                    {0.f, 8.f, 20.f, 1, false}, // Surface 9
                    {0.f, 5.f, 20.f, 10, false}, // Surface 10
                    {0.f, 5.f, 20.f, 10, false}, // Surface 11
                    {0.f, 5.f, 20.f, 10, false}, // Surface 12
                    {0.f, 0.f, 0.f, 11, false}, // Surface 13
                    {0.f, 0.f, 0.f, 0, false}, // Surface 14
                    {0.f, 8.f, 20.f, 1, false}, // Surface 15
                }},
            }};
        }
    }

    ParticleAssets LoadVehicleParticles(std::filesystem::path const &gameData, NFSVersion version, bool night) {
        bool const highStakes = version == NFSVersion::NFS_4;
        if (!highStakes && version != NFSVersion::NFS_3) return {};
        ParticleAssets result;
        result.definitions = highStakes ? HighStakesDefinitions() : HotPursuitDefinitions();
        result.surfaces = highStakes ? HighStakesSurfaces() : HotPursuitSurfaces();
        result.slipScale = highStakes ? 1.f : 10.f;
        result.smokeThreshold = highStakes ? .5f : 5.f;
        result.rubberParticle = 6; // SP06/SN06: tyre smoke.
        result.definitions[12].wheelspinBoost = false; // Leaves depend on road speed only.
        result.halveFrontEmission = highStakes;
        FshArchive archive;
        auto const path = gameData / (highStakes ? "gameart/sfx.fsh" : "render/pc/sfx.fsh");
        if (!archive.Load(path.string())) throw std::runtime_error(archive.LastError());
        for (unsigned type = 1; type < result.definitions.size(); ++type) {
            if (!result.definitions[type].count) continue;
            char name[5];
            std::snprintf(name, sizeof(name), night ? "SN%02u" : "SP%02u", type);
            auto const *texture = archive.GetTexture(name);
            if (!texture) { result.definitions[type].count = 0; continue; }
            auto &image = result.images[type];
            image = {texture->Width(), texture->Height(), texture->ToRGBA()};
            // Some indexed SFX images have no explicit alpha. Their black
            // background is a colour key, not an opaque billboard rectangle.
            if (!texture->HasAlpha())
                for (size_t pixel = 0; pixel < image.rgba.size(); pixel += 4)
                    if (!(image.rgba[pixel] | image.rgba[pixel+1] | image.rgba[pixel+2])) image.rgba[pixel+3] = 0;
        }
        return result;
    }
}
