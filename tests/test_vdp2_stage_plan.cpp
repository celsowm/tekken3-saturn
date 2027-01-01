/* Host check of LibSaturn's pure VDP2 cycle planner for the stage layers.
 * No game data: the configurations mirror src/saturn/stage_vdp2.c's banks and
 * ask whether a third cell layer (a separate sky/near NBG2) would be timed. */
#include <cstdio>
#include "src/hal/vdp2/nbg_logic.hpp"
#include "src/hal/vdp2/rotation_logic.hpp"

using namespace saturn::hal::vdp2;
using namespace saturn::hal::vdp2::nbg;

static Layer cell(Colors colours, bool one_word, uint32_t plane, uint8_t char_banks,
                  uint8_t priority, uint8_t pages_x = 1u, uint8_t pages_y = 1u) {
    Layer l{};
    l.enabled = true;
    l.bitmap = false;
    l.colors = colours;
    l.pn_one_word = one_word;
    l.char_2x2 = false;
    l.pages_x = pages_x;
    l.pages_y = pages_y;
    l.priority = priority;
    l.transparent = true;
    l.char_banks = char_banks;
    for (int p = 0; p < 4; ++p) l.plane_address[p] = plane;
    return l;
}

static int current_layers(Layer layers[4]) {
    for (int i = 0; i < 4; ++i) layers[i] = Layer{};
    /* NBG0: 16-colour 2-word cells, 2x1 pages, names at 0x68000/0x70000 (B1),
     * characters in A0/A1, line scroll table in A1. */
    layers[0] = cell(Colors::C16, false, 0x68000u, 0x3u, 1u, 2u, 1u);
    layers[0].plane_address[0] = 0x68000u;
    layers[0].plane_address[1] = 0x70000u;
    layers[0].plane_address[2] = 0x68000u;
    layers[0].plane_address[3] = 0x70000u;
    layers[0].ls_h = true;
    layers[0].ls_zoom = true;
    layers[0].ls_interval = 0u;
    layers[0].ls_address = 0x3d000u;
    /* NBG1: the particles' 32768-colour 2-word layer in B1 (names 0x60000, chars 0x64000). */
    layers[1] = cell(Colors::C32768, false, 0x60000u, 0x8u, 7u);
    return 0;
}

int main() {
    Layer layers[4];
    current_layers(layers);
    Plan plan = plan_cycles(layers, true, true, nullptr);
    if (plan.status != Status::Ok) {
        std::fprintf(stderr, "current NBG0+NBG1 plan refused: %d\n", (int)plan.status);
        return 1;
    }
    /* RBG0's 512 x 256 8-bit floor bitmap in B0 and parameter table in A1 is a valid
     * rotation configuration (the layer manager runs it beside NBG0/NBG1). */
    rot::Layer rbg{};
    rbg.enabled = true;
    rbg.bitmap = true;
    rbg.colors = Colors::C256;
    rbg.bitmap_512_high = false;
    rbg.bitmap_address = 0x40000u;
    rbg.char_banks = 0x04u;                 /* B0 */
    rbg.table_address = 0x3c000u;           /* A1 */
    rbg.parameter_mode = 0u;
    rbg.coefficients_a.enabled = true;
    rbg.coefficients_a.mode = 0u;
    rbg.coefficients_a.one_word = false;
    if (rot::validate(rbg) != rot::Status::Ok) {
        std::fprintf(stderr, "RBG0 floor bitmap configuration refused\n");
        return 1;
    }
    /* A separate 16-colour NBG2 sky/near layer whose names and characters share the
     * free tail of B1 is still accepted by the cycle planner (the Phase 3 blocker is
     * VRAM/CRAM capacity, not the access-cycle pattern). */
    layers[2] = cell(Colors::C16, false, 0x78000u, 0x8u, 0u);
    plan = plan_cycles(layers, true, true, nullptr);
    if (plan.status != Status::Ok) {
        std::fprintf(stderr, "hypothetical NBG2 layer refused by planner: %d\n", (int)plan.status);
        return 1;
    }
    std::puts("vdp2 stage layer plan: OK");
    return 0;
}
