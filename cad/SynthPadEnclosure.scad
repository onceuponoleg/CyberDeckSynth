// ============================================================================
// CYBER DECK SYNTH
// Integrated Lid-Post Gussets + Deep Bottom Lid (+15mm Wire Clearance) + 2-Color Labels
// Dimensions: 248 x 228 x 34 mm (+6.5 mm black speaker pod, +LID_AIR_GAP bottom tub)
// 100% Support-Free on Bambu Lab P1S (256 x 256 mm build plate)
// Electronics: 2x ESP32-S3 (56.3x28) + MUX v599 (40x27.5) + MAX98357A (27.5x28.5)
// Display: PCB 57x37.4 / metal frame 47x35x3 / active window 40x30 (internal mount)
// Speaker: flange D=50 / frame 52.2x52.2 / mounting holes D=4 on 59 mm diag / H=29
// ============================================================================

// RENDER / STL EXPORT MODES:
// Preview:   "assembly" | "xray" | "exploded"
// Test:      "calib_plate" + "calib_labels" (10-min fit & 2-color test plate)
// Print:     "top_shell" + "labels_inlay"   (Plate 1 — 2 colors, flush face-down on PEI)
//            "bottom_lid"                   (Plate 2 — black deep tub lid)
//            "black_parts"                  (Plate 3 — black speaker_pod + pcb_bridge)
//            "white_decor"                  (Plate 4 — white speaker collar + logo dashes)
// Single:    "speaker_pod" | "pcb_bridge"
PART_TO_RENDER = "top_shell";

// EXTRA WIRE CLEARANCE IN BOTTOM LID (from standoff plane Z=2.0 down to inner floor):
// 15.0 mm — optimal (+15 mm wire clearance & ~+83 ml speaker chamber volume)
// Can be set to 10.0, 15.0, 20.0 (or 0.0 for the legacy flat bottom lid)
LID_AIR_GAP = 15.0;

// FRONT PANEL LABEL MODE:
// "flush_inlay" — 2 layers (0.40 mm) flush 2-color inlay on PEI (AMS or manual swap)
//                 Export BOTH "top_shell" and "labels_inlay" and load together in slicer
// "clean"       — completely smooth blank black front face with no text cutouts
LABEL_MODE = "flush_inlay";

// INTEGRATED REINFORCEMENT GUSSETS FOR BOTTOM-LID STANDOFF POSTS:
// true  — monolithically braces all perimeter/chamber posts to shell walls (recommended)
// false — legacy freestanding cylindrical posts
REINFORCE_LID_POSTS = true;

// BOTTOM LID FASTENING METHOD:
// true  — M3 heat-set brass inserts (hole D=4.6 mm, post OD=8.6 mm)
// false — direct M3 self-tapping into plastic (hole D=2.8 mm, post OD=7.4 mm)
USE_BRASS_INSERTS = false;

// INTERNAL DISPLAY RECESS DEPTH:
// 1.6 mm — display frame recessed into ceiling (glass sits 1.4 mm behind front face)
// 0.0 mm — no pocket, frame sits flush against ceiling (glass sits 3.0 mm behind face)
DISP_RECESS = 1.6;

// DISPLAY PCB X-OFFSET RELATIVE TO 40x30 ACTIVE VIEWING AREA:
// +1.5 mm — wide metal bezel edge (5+ mm) on the RIGHT
// -1.5 mm — wide metal bezel edge (5+ mm) on the LEFT
DISP_PCB_SHIFT_X = 1.5;

SHOW_MOCK_HARDWARE = true;
SHOW_P1S_BED       = true;

// Flush label typography: 2 layers at 0.20 mm + bold sans font tuned for 0.4 mm nozzle
LABEL_FONT  = "Liberation Sans:style=Bold";
LABEL_SIZE  = 3.9;
LABEL_DEPTH = 0.40;

$fn = 32;

// ----------------------------------------------------------------------------
// 1. PRIMARY DIMENSIONS (Optimized for fast 0.4 mm nozzle printing)
// ----------------------------------------------------------------------------
W        = 248.0;
D        = 228.0;
H        = 34.0;
top_t    = 3.0;
bot_t    = 2.0;
wall     = 2.6;
corner_r = 5.0;
bevel    = 6.0;
lid_in   = bevel + 2.4;

// ----------------------------------------------------------------------------
// 2. HARDWARE & FASTENER FIT DIMENSIONS
// ----------------------------------------------------------------------------
insert_d = USE_BRASS_INSERTS ? 4.6 : 2.8;
insert_h = USE_BRASS_INSERTS ? 5.5 : 8.5;
screw_d  = 3.4;
csink_d  = 6.2;

d_enc    = 7.0;      // EC11 rotary encoder (M6.5 thread, 7 mm length)
d_pot    = 7.0;      // Potentiometer (M6.5 thread, 6 mm length, 16 mm body)
d_tog    = 6.0;      // MTS-102 / MTS-103 toggle switch (M5.5 thread, 9 mm length)
d_btn    = 12.0;     // Momentary push button (M11.5 thread, 20 mm depth)
d_usbc   = 12.0;     // Round panel-mount USB-C port (M11.5 thread, 22 mm depth)

// ----------------------------------------------------------------------------
// 3. ELECTRONICS GEOMETRY & FRONT PANEL LAYOUT
// ----------------------------------------------------------------------------
DISP_POS      = [52.0, 190.0];
DISP_WIN_W    = 40.0;
DISP_WIN_H    = 30.0;
DISP_FRAME_W  = 47.8;
DISP_FRAME_H  = 35.8;
DISP_PCB_W    = 57.0;
DISP_PCB_H    = 37.4;
DISP_HOLE_DX  = 51.9;
DISP_HOLE_DY  = 31.4;

CMD_Y     = 204.0;
CMD_X     = [108.0, 136.0];
VOL_POS   = [122.0, 173.0];
USBC_X    = 122.0;
USBC_Z    = 15.0;

SPK_POS     = [199.0, 190.0];
SPK_BOLT    = 41.72;
SPK_CUT_SQ  = 56.0;
POD_OUTER   = 64.0;
POD_R       = 10.0;
POD_H       = 6.5;
COLLAR_OUT  = 67.6;
COLLAR_R    = 11.8;
COLLAR_H    = 1.4;
CHAM_X0     = 150.0;
CHAM_Y0     = 154.0;

ROW_Y     = [141.5, 111.5, 81.5];
ENC_X     = [22.0, 54.0, 86.0, 118.0];
TOG_X     = [154.0, 180.0];
EQ_X      = 216.0;

BTN_BRAIN = [[28, 50.5],  [58, 50.5],  [28, 22.5],  [58, 22.5]];
BTN_SOUND = [[109, 50.5], [139, 50.5], [109, 22.5], [139, 22.5]];
BTN_FX    = [[190, 50.5], [220, 50.5], [190, 22.5], [220, 22.5]];

LID_SCREWS = [
    [13, 13],  [124, 13],  [235, 13],
    [13, 158], [154, 158], [235, 158],
    [13, 215], [154, 215], [235, 215]
];

BRIDGE_Z    = 18.0;
BRIDGE_T    = 1.6;
BRIDGE_PINS = [[11.0, 67.5], [138.0, 67.5], [11.0, 126.5], [138.0, 145.5]];

// ----------------------------------------------------------------------------
// 4. WHITE ACCENT DECOR: SPEAKER COLLAR + LOGO UNDERLINE DASHES
// ----------------------------------------------------------------------------
BAR_W = 2.6;
BAR_H = 1.0;

TRIM_BARS = [
    [45.5, 212.5, 27.0, false], // A1: left accent bar under logo (X=32..59)
    [67.5, 212.5,  9.0, false]  // A2: right accent bar under logo (X=63..72)
];

// ----------------------------------------------------------------------------
// 5. PANEL LABEL MAP [X, Y, "TEXT", FONT_SIZE]
// ----------------------------------------------------------------------------
LBL_DY_ROW = -12.0;
LBL_DY_BTN = -12.0;

LABELS_MAIN = [
    [DISP_POS[0], 220.0, "CYBER-DECK", 4.0],
    [CMD_X[0],    219.5, "PWR",        3.7],
    [CMD_X[1],    219.5, "DRV",        3.7],
    [VOL_POS[0],  158.5, "VOLUME",     3.7],

    [ENC_X[0], ROW_Y[0] + LBL_DY_ROW, "BPM",   LABEL_SIZE],
    [ENC_X[1], ROW_Y[0] + LBL_DY_ROW, "TENS",  LABEL_SIZE],
    [ENC_X[2], ROW_Y[0] + LBL_DY_ROW, "DEJA",  LABEL_SIZE],
    [ENC_X[3], ROW_Y[0] + LBL_DY_ROW, "DENS",  LABEL_SIZE],
    [TOG_X[0], ROW_Y[0] + LBL_DY_ROW, "GENRE", LABEL_SIZE],
    [TOG_X[1], ROW_Y[0] + LBL_DY_ROW, "MOOD",  LABEL_SIZE],
    [EQ_X,     ROW_Y[0] + LBL_DY_ROW, "HIGH",  LABEL_SIZE],

    [ENC_X[0], ROW_Y[1] + LBL_DY_ROW, "BEAT",  LABEL_SIZE],
    [ENC_X[1], ROW_Y[1] + LBL_DY_ROW, "CUT",   LABEL_SIZE],
    [ENC_X[2], ROW_Y[1] + LBL_DY_ROW, "GROWL", LABEL_SIZE],
    [ENC_X[3], ROW_Y[1] + LBL_DY_ROW, "TIMB",  LABEL_SIZE],
    [TOG_X[0], ROW_Y[1] + LBL_DY_ROW, "ENG",   LABEL_SIZE],
    [TOG_X[1], ROW_Y[1] + LBL_DY_ROW, "DKILL", LABEL_SIZE],
    [EQ_X,     ROW_Y[1] + LBL_DY_ROW, "MID",   LABEL_SIZE],

    [ENC_X[0], ROW_Y[2] + LBL_DY_ROW, "SHIM",  LABEL_SIZE],
    [ENC_X[1], ROW_Y[2] + LBL_DY_ROW, "ECHO",  LABEL_SIZE],
    [ENC_X[2], ROW_Y[2] + LBL_DY_ROW, "PUMP",  LABEL_SIZE],
    [ENC_X[3], ROW_Y[2] + LBL_DY_ROW, "GHOST", LABEL_SIZE],
    [TOG_X[0], ROW_Y[2] + LBL_DY_ROW, "SPACE", LABEL_SIZE],
    [TOG_X[1], ROW_Y[2] + LBL_DY_ROW, "FXOFF", LABEL_SIZE],
    [EQ_X,     ROW_Y[2] + LBL_DY_ROW, "LOW",   LABEL_SIZE],

    [BTN_BRAIN[0][0], BTN_BRAIN[0][1] + LBL_DY_BTN, "SEED", 3.6],
    [BTN_BRAIN[1][0], BTN_BRAIN[1][1] + LBL_DY_BTN, "MUT",  3.6],
    [BTN_BRAIN[2][0], BTN_BRAIN[2][1] + LBL_DY_BTN, "ARP",  3.6],
    [BTN_BRAIN[3][0], BTN_BRAIN[3][1] + LBL_DY_BTN, "TAP",  3.6],

    [BTN_SOUND[0][0], BTN_SOUND[0][1] + LBL_DY_BTN, "SOLO", 3.6],
    [BTN_SOUND[1][0], BTN_SOUND[1][1] + LBL_DY_BTN, "FILL", 3.6],
    [BTN_SOUND[2][0], BTN_SOUND[2][1] + LBL_DY_BTN, "OCT-", 3.6],
    [BTN_SOUND[3][0], BTN_SOUND[3][1] + LBL_DY_BTN, "OCT+", 3.6],

    [BTN_FX[0][0],    BTN_FX[0][1]    + LBL_DY_BTN, "STUT", 3.6],
    [BTN_FX[1][0],    BTN_FX[1][1]    + LBL_DY_BTN, "STOP", 3.6],
    [BTN_FX[2][0],    BTN_FX[2][1]    + LBL_DY_BTN, "RISE", 3.6],
    [BTN_FX[3][0],    BTN_FX[3][1]    + LBL_DY_BTN, "VOX",  3.6]
];

// ============================================================================
// HELPER MODULES
// ============================================================================
module rrect(w, h, r, center = false) {
    translate(center ? [-w/2, -h/2] : [0, 0])
        offset(r = r) offset(r = -r) square([w, h], center = false);
}

module slot_2d(len, wid) {
    hull() {
        translate([-len/2 + wid/2, 0]) circle(d = wid);
        translate([ len/2 - wid/2, 0]) circle(d = wid);
    }
}

module outer_beveled_slab() {
    hull() {
        translate([bevel, bevel, 0])
            linear_extrude(0.1)
                rrect(W - 2*bevel, D - 2*bevel, max(1.5, corner_r - 2.0));
        translate([0, 0, bevel])
            linear_extrude(H - bevel)
                rrect(W, D, corner_r);
    }
}

module inner_cavity() {
    hull() {
        translate([lid_in, lid_in, bot_t - 0.1])
            linear_extrude(0.2)
                rrect(W - 2*lid_in, D - 2*lid_in, 2.0);
        translate([wall, wall, bot_t + (lid_in - wall)])
            linear_extrude(H - top_t - (bot_t + (lid_in - wall)))
                rrect(W - 2*wall, D - 2*wall, max(1.5, corner_r - 1.5));
    }
}

// Integrated structural gussets connecting bottom-lid screw posts to shell walls.
// Prints 100% support-free face-down; clears bottom lid rim and speaker chamber lip.
module corner_gusset_2d(px, py, sx, sy, w) {
    hull() {
        translate([px, py]) circle(d = w);
        translate([px + sx * 14.0, py]) circle(d = w);
    }
    hull() {
        translate([px, py]) circle(d = w);
        translate([px, py + sy * 14.0]) circle(d = w);
    }
}

module wall_gusset_2d(px, py, dx, dy, w, fw) {
    hull() {
        translate([px, py]) circle(d = w);
        translate([px + dx * 12.0, py + dy * 12.0])
            square([dx == 0 ? fw : 2.0, dy == 0 ? fw : 2.0], center = true);
    }
}

module lid_column_gussets() {
    rib_w   = 4.2;
    flare_w = 10.0;
    z_ext   = bot_t + 0.6;   // 2.6 mm: 0.6 mm clearance above bottom_lid upper flange (Z=2.0)
    z_cham  = bot_t + 2.6;   // 4.6 mm: 0.8 mm clearance above speaker chamber sealing lip (Z=3.8)
    z_top   = H - 0.5;       // 33.5 mm: fused cleanly into the 3.0 mm top deck

    // 1. Exterior corner posts (3 corners outside the acoustic chamber)
    translate([0, 0, z_ext])
        linear_extrude(z_top - z_ext) {
            corner_gusset_2d(13,  13,  -1, -1, rib_w); // Front-left corner
            corner_gusset_2d(235, 13,   1, -1, rib_w); // Front-right corner
            corner_gusset_2d(13,  215, -1,  1, rib_w); // Back-left corner (clears rear vent at X=20)
        }

    // 2. Exterior straight-wall posts (flared trapezoid ribs for X/Y stiffness)
    translate([0, 0, z_ext])
        linear_extrude(z_top - z_ext) {
            wall_gusset_2d(124, 13,   0, -1, rib_w, flare_w); // Front-center
            wall_gusset_2d(13,  158, -1,  0, rib_w, flare_w); // Left-mid (clears side vent at Y=142.5)
        }

    // 3. Acoustic chamber posts (stopped at Z=4.6 to clear bottom_lid sealing lip at Z=3.8)
    //    Note: Inner chamber corner [154, 158] is already fused into both partition walls.
    translate([0, 0, z_cham])
        linear_extrude(z_top - z_cham) {
            // Back-right corner inside speaker chamber
            corner_gusset_2d(235, 215, 1, 1, rib_w);

            // Right wall + chamber front wall [235, 158] (flush with CHAM_Y0, clears speaker cutout)
            polygon(points = [
                [235.0,   CHAM_Y0],
                [W + 1.0, CHAM_Y0],
                [W + 1.0, 158.0 + 4.5],
                [235.0,   158.0 + rib_w / 2]
            ]);

            // Back wall + chamber left wall [154, 215] (flush with CHAM_X0, clears speaker cutout)
            polygon(points = [
                [CHAM_X0,             215.0],
                [CHAM_X0,             D + 1.0],
                [154.0 + 4.5,         D + 1.0],
                [154.0 + rib_w / 2,   215.0]
            ]);
        }
}

module louver_grille_2d() {
    slots = [
        [-19.2, 31.0],
        [-14.4, 42.0],
        [ -9.6, 46.0],
        [ -4.8, 46.0],
        [  0.0, 46.0],
        [  4.8, 46.0],
        [  9.6, 46.0],
        [ 14.4, 42.0],
        [ 19.2, 31.0]
    ];
    for (s = slots) {
        translate([0, s[0]]) slot_2d(s[1], 3.2);
    }
}

module open_edge_cradle(pw, pd, wall_h = 3.8, corner_len = 5.5, open_ends = false) {
    bt = 1.6;
    tol = 0.25;
    difference() {
        translate([-bt, -bt, 0]) cube([pw + 2*bt, pd + 2*bt, wall_h]);
        translate([-tol, -tol, -0.5]) cube([pw + 2*tol, pd + 2*tol, wall_h + 1]);
        translate([-bt - 1, corner_len, -0.5])
            cube([pw + 2*bt + 2, pd - 2*corner_len, wall_h + 1]);
        if (open_ends) {
            translate([corner_len, -bt - 1, -0.5])
                cube([pw - 2*corner_len, pd + 2*bt + 2, wall_h + 1]);
        } else {
            translate([6.0, -bt - 1, -0.5])
                cube([pw - 12.0, pd + 2*bt + 2, wall_h + 1]);
        }
    }
}

module white_trim_bar(len, wid = BAR_W, h = BAR_H, vertical = false) {
    rotate([0, 0, vertical ? 90 : 0]) {
        hull() {
            linear_extrude(0.35) rrect(len, wid, 0.8, center = true);
            translate([0, 0, h - 0.1])
                linear_extrude(0.1) rrect(len - 0.6, wid - 0.6, 0.5, center = true);
        }
        if (len >= 20.0) {
            dx = len/2 - 7.0;
            for (sx = [-1, 1])
                translate([sx * dx, 0, -1.4])
                    linear_extrude(1.7) rrect(5.0, 1.5, 0.4, center = true);
        } else {
            translate([0, 0, -1.4])
                linear_extrude(1.7) rrect(4.5, 1.5, 0.4, center = true);
        }
    }
}

module trim_bar_slots(len, vertical = false) {
    rotate([0, 0, vertical ? 90 : 0]) {
        if (len >= 20.0) {
            dx = len/2 - 7.0;
            for (sx = [-1, 1])
                translate([sx * dx, 0, -1.6])
                    linear_extrude(2.1) rrect(5.4, 1.9, 0.5, center = true);
        } else {
            translate([0, 0, -1.6])
                linear_extrude(2.1) rrect(4.9, 1.9, 0.5, center = true);
        }
    }
}

module panel_graphics_2d() {
    for (lbl = LABELS_MAIN) {
        translate([lbl[0], lbl[1]])
            text(lbl[2], size = lbl[3], font = LABEL_FONT,
                 halign = "center", valign = "center");
    }
    // Toggle position dots: 2-position (MTS-102) and 3-position (MTS-103)
    for (dy = [-6.5, 6.5]) translate([CMD_X[0] + 6.5, CMD_Y + dy]) circle(d = 1.6);
    for (dy = [-6.5, 6.5]) translate([CMD_X[1] + 6.5, CMD_Y + dy]) circle(d = 1.6);
    for (ry = ROW_Y) {
        for (dy = [-6.0, 0, 6.0]) translate([TOG_X[0] + 6.5, ry + dy]) circle(d = 1.5);
        for (dy = [-6.0, 6.0])    translate([TOG_X[1] + 6.5, ry + dy]) circle(d = 1.5);
    }
}

module panel_graphics_3d(extra_top = 0.0) {
    translate([0, 0, H - LABEL_DEPTH])
        linear_extrude(LABEL_DEPTH + extra_top)
            panel_graphics_2d();
}

// ============================================================================
// PART 1: TOP MONOBLOCK SHELL (top_shell — Black PLA Matte, face-down on PEI)
// ============================================================================
module part_top_shell() {
    pcb_cx = DISP_POS[0] + DISP_PCB_SHIFT_X;
    pcb_cy = DISP_POS[1];
    disp_standoff_h = 3.0 - DISP_RECESS;

    difference() {
        union() {
            // Main beveled shell + bottom lid rabbet cutout
            difference() {
                outer_beveled_slab();
                inner_cavity();
                translate([lid_in - 0.3, lid_in - 0.3, -0.5])
                    linear_extrude(bot_t + 0.7)
                        rrect(W - 2*lid_in + 0.6, D - 2*lid_in + 0.6, 2.2);
            }

            // Sealed acoustic speaker chamber partition walls
            intersection() {
                outer_beveled_slab();
                union() {
                    translate([CHAM_X0, CHAM_Y0, bot_t])
                        cube([2.4, D - CHAM_Y0, H - bot_t - 0.5]);
                    translate([CHAM_X0, CHAM_Y0, bot_t])
                        cube([W - CHAM_X0, 2.4, H - bot_t - 0.5]);
                }
            }

            // 9 bottom-lid mounting posts + integrated structural wall gussets
            intersection() {
                outer_beveled_slab();
                union() {
                    for (p = LID_SCREWS)
                        translate([p[0], p[1], bot_t])
                            cylinder(d = USE_BRASS_INSERTS ? 8.6 : 7.4, h = H - bot_t - 0.5);
                    if (REINFORCE_LID_POSTS) {
                        lid_column_gussets();
                    }
                }
            }

            // 4 internal PCB bridge mounting pins
            for (p = BRIDGE_PINS) {
                translate([p[0], p[1], BRIDGE_Z])
                    cylinder(d = 6.8, h = H - top_t - BRIDGE_Z + 0.5);
                translate([p[0], p[1], BRIDGE_Z - BRIDGE_T - 2.2])
                    cylinder(d = 3.2, h = BRIDGE_T + 2.5);
            }

            // 4 internal display alignment/mounting pins
            for (sx = [-1, 1], sy = [-1, 1]) {
                px = pcb_cx + sx * DISP_HOLE_DX / 2;
                py = pcb_cy + sy * DISP_HOLE_DY / 2;
                if (disp_standoff_h > 0.05) {
                    translate([px, py, H - top_t - disp_standoff_h])
                        cylinder(d = 4.4, h = disp_standoff_h + 0.5);
                }
                translate([px, py, H - top_t - disp_standoff_h - 3.6])
                    cylinder(d = 2.65, h = 4.0);
            }
        }

        // Flush 2-color panel label cutouts (0.40 mm = 2 layers at 0.20 mm)
        if (LABEL_MODE == "flush_inlay") {
            panel_graphics_3d(extra_top = 0.5);
        }

        // Hidden mounting slots for the 2 white accent dashes under the CYBER-DECK logo
        for (b = TRIM_BARS)
            translate([b[0], b[1], H])
                trim_bar_slots(b[2], vertical = b[3]);

        // Clean active display viewing window (40.0 x 30.0 mm)
        translate([DISP_POS[0] - DISP_WIN_W/2, DISP_POS[1] - DISP_WIN_H/2, H - top_t - 1])
            cube([DISP_WIN_W, DISP_WIN_H, top_t + 2]);

        // Internal pocket for display metal frame
        if (DISP_RECESS > 0.05) {
            translate([pcb_cx - DISP_FRAME_W/2, pcb_cy - DISP_FRAME_H/2, H - top_t - 0.2])
                cube([DISP_FRAME_W, DISP_FRAME_H, DISP_RECESS + 0.2]);
        }

        // Master toggles (PWR, DRV) and Master VOLUME potentiometer + anti-rotation tabs
        for (cx = CMD_X)
            translate([cx, CMD_Y, H - top_t - 1]) cylinder(d = d_tog, h = top_t + 2);
        translate([VOL_POS[0], VOL_POS[1], H - top_t - 1])
            cylinder(d = d_pot, h = top_t + 2);
        for (ang = [0, 90, 180, 270])
            translate([VOL_POS[0], VOL_POS[1], H - top_t - 0.1])
                rotate([0, 0, ang])
                    translate([8.0, 0, 1.1]) cube([1.8, 2.6, 2.3], center = true);

        // Speaker cutout & raised pod locking aperture (56 x 56 mm, R=5.5)
        translate([SPK_POS[0], SPK_POS[1], H - top_t - 1])
            linear_extrude(top_t + 2) rrect(SPK_CUT_SQ, SPK_CUT_SQ, 5.5, center = true);

        // Center matrix: 4x3 Encoders | 2x3 Toggles | 1x3 Vertical EQ pots
        for (ry = ROW_Y) {
            for (ex = ENC_X) {
                translate([ex, ry, H - top_t - 1]) cylinder(d = d_enc, h = top_t + 2);
                for (sy = [-1, 1])
                    translate([ex, ry + sy * 5.8, H - top_t + 0.7])
                        cube([2.8, 2.2, 1.6], center = true);
            }
            for (tx = TOG_X)
                translate([tx, ry, H - top_t - 1]) cylinder(d = d_tog, h = top_t + 2);

            translate([EQ_X, ry, H - top_t - 1]) cylinder(d = d_pot, h = top_t + 2);
            for (ang = [0, 90, 180, 270])
                translate([EQ_X, ry, H - top_t - 0.1])
                    rotate([0, 0, ang])
                        translate([8.0, 0, 1.1]) cube([1.8, 2.6, 2.3], center = true);
        }

        // Bottom performance strip: 12x 12.0 mm momentary buttons
        for (bp = concat(BTN_BRAIN, BTN_SOUND, BTN_FX))
            translate([bp[0], bp[1], H - top_t - 1]) cylinder(d = d_btn, h = top_t + 2);

        // Brass insert / self-tapping M3 pilot holes in bottom-lid posts
        for (p = LID_SCREWS)
            translate([p[0], p[1], bot_t - 0.5]) cylinder(d = insert_d, h = insert_h + 0.5);

        // Rear USB-C power port
        translate([USBC_X, D - wall - 1, USBC_Z])
            rotate([-90, 0, 0]) cylinder(d = d_usbc, h = wall + 3);

        // Rear exhaust ventilation slots (electronics zone only)
        for (vx = [20 : 9.0 : 94]) {
            translate([vx, D - wall - 1, 18.5])
                rotate([-90, 0, 0]) linear_extrude(wall + 3)
                    rotate([0, 0, 90]) slot_2d(14.0, 3.4);
        }

        // Left side exhaust ventilation slots (opposite 2x ESP32-S3 boards)
        for (vy = [76 : 9.5 : 144]) {
            translate([-1, vy, 18.5])
                rotate([0, 90, 0]) linear_extrude(wall + 3)
                    slot_2d(14.0, 3.4);
        }

        // Sealed 4.5 mm wire pass-through into speaker chamber
        translate([CHAM_X0 - 1, 174, 16.0]) rotate([0, 90, 0]) cylinder(d = 4.5, h = 5.0);
    }
}

// ============================================================================
// PART 2: DEEP REMOVABLE BOTTOM TUB LID (bottom_lid — 0 Supports)
// Extra wire clearance = LID_AIR_GAP below the standoff mating plane (Z = 2.0)
// ============================================================================
module bottom_lid_outer() {
    gap      = LID_AIR_GAP;
    z_bot    = -gap;
    bot_cham = min(1.2, gap * 0.25);
    ow       = W - 2*bevel;
    od       = D - 2*bevel;
    or_rad   = max(1.5, corner_r - 2.0);
    lw       = W - 2*lid_in;
    ld       = D - 2*lid_in;

    union() {
        // Lower tub flush with top_shell bottom footprint (236 x 216 mm) + bottom chamfer
        hull() {
            translate([bevel + bot_cham, bevel + bot_cham, z_bot])
                linear_extrude(0.1)
                    rrect(ow - 2*bot_cham, od - 2*bot_cham, max(1.0, or_rad - bot_cham));
            translate([bevel, bevel, z_bot + bot_cham])
                linear_extrude(gap - bot_cham)
                    rrect(ow, od, or_rad);
        }
        // Upper seating flange (nests into top_shell rabbet at Z = 0..2.0)
        translate([lid_in, lid_in, -0.2])
            linear_extrude(bot_t + 0.2)
                rrect(lw, ld, 2.0);
    }
}

module part_bottom_lid() {
    lw = W - 2*lid_in;
    ld = D - 2*lid_in;

    if (LID_AIR_GAP <= 0.1) {
        // Legacy flat bottom lid (when LID_AIR_GAP = 0)
        difference() {
            union() {
                translate([lid_in, lid_in, 0])
                    linear_extrude(bot_t) rrect(lw, ld, 2.0);

                difference() {
                    translate([CHAM_X0 + 2.8, CHAM_Y0 + 2.8, bot_t - 0.4])
                        difference() {
                            cube([W - lid_in - CHAM_X0 - 3.4, D - lid_in - CHAM_Y0 - 3.4, 2.2]);
                            translate([2.0, 2.0, -0.5])
                                cube([W - lid_in - CHAM_X0 - 7.4, D - lid_in - CHAM_Y0 - 7.4, 3.2]);
                        }
                    for (p = LID_SCREWS)
                        translate([p[0], p[1], bot_t - 0.6]) cylinder(d = 9.8, h = 3.6);
                }
            }

            for (p = LID_SCREWS) {
                translate([p[0], p[1], -0.5]) cylinder(d = screw_d, h = bot_t + 1);
                translate([p[0], p[1], -0.1]) cylinder(d1 = csink_d, d2 = screw_d, h = 1.6);
            }

            for (vx = [22 : 9.5 : 130]) {
                translate([vx, 108.0, -0.5])
                    linear_extrude(bot_t + 1)
                        rotate([0, 0, 90]) slot_2d(54.0, 3.8);
            }

            for (fx = [26, W - 26], fy = [24, D - 24])
                translate([fx, fy, -0.1]) cylinder(d = 12.4, h = 0.7);
        }
    } else {
        // Deep tub bottom lid (+LID_AIR_GAP wire space below Z = 2.0)
        gap      = LID_AIR_GAP;
        z_bot    = -gap;
        z_in     = z_bot + bot_t;       // Inner floor: exactly LID_AIR_GAP below Z = 2.0
        low_in   = bevel + wall;        // Inner tub wall (8.6 mm -> 2.6 mm wall thickness)
        cav_in   = lid_in + 2.6;        // Inner edge of upper flange (11.0 mm)
        ramp_h   = min(cav_in - low_in, max(0.5, gap - bot_t - 0.5)); // 45-deg support-free ramp

        well_od  = 10.8;                // Screw well outer diameter
        well_id  = 7.6;                 // Screw tunnel ID for M3 head & screwdriver shaft
        cone_h   = (well_id - screw_d) / 2; // 2.1 mm -> exact 45-deg overhang (0 supports)
        neck_h   = 1.2;                 // Cylindrical M3 neck at top of well
        cone_top = bot_t - neck_h;      // +0.8 mm
        cone_bot = cone_top - cone_h;   // -1.3 mm

        difference() {
            union() {
                // 1. Hollowed bottom tub for wiring harnesses
                difference() {
                    bottom_lid_outer();
                    union() {
                        translate([low_in, low_in, z_in])
                            linear_extrude(max(0.2, -ramp_h - z_in + 0.1))
                                rrect(W - 2*low_in, D - 2*low_in, 2.0);
                        hull() {
                            translate([low_in, low_in, -ramp_h])
                                linear_extrude(0.1)
                                    rrect(W - 2*low_in, D - 2*low_in, 2.0);
                            translate([cav_in, cav_in, 0.0])
                                linear_extrude(0.1)
                                    rrect(W - 2*cav_in, D - 2*cav_in, 1.5);
                        }
                        translate([cav_in, cav_in, 0.0])
                            linear_extrude(bot_t + 1.0)
                                rrect(W - 2*cav_in, D - 2*cav_in, 1.5);
                    }
                }

                // 2. Sealed speaker chamber partition extension down to tub floor
                //    4.8 mm thickness fully supports both top_shell wall (2.4 mm) and sealing lip (2.0 mm)
                intersection() {
                    bottom_lid_outer();
                    union() {
                        translate([CHAM_X0, CHAM_Y0, z_in - 0.4])
                            cube([4.8, D - CHAM_Y0, bot_t - z_in + 0.4]);
                        translate([CHAM_X0, CHAM_Y0, z_in - 0.4])
                            cube([W - CHAM_X0, 4.8, bot_t - z_in + 0.4]);
                    }
                }

                // 3. Speaker chamber acoustic sealing lip (nests into top_shell at Z = 2.0..3.8)
                difference() {
                    translate([CHAM_X0 + 2.8, CHAM_Y0 + 2.8, bot_t - 0.4])
                        difference() {
                            cube([W - lid_in - CHAM_X0 - 3.4, D - lid_in - CHAM_Y0 - 3.4, 2.2]);
                            translate([2.0, 2.0, -0.5])
                                cube([W - lid_in - CHAM_X0 - 7.4, D - lid_in - CHAM_Y0 - 7.4, 3.2]);
                        }
                    for (p = LID_SCREWS)
                        translate([p[0], p[1], bot_t - 0.6]) cylinder(d = 9.8, h = 3.6);
                }

                // 4. 9 M3 screw wells reaching exactly up to the standoff plane Z = 2.0
                intersection() {
                    bottom_lid_outer();
                    for (p = LID_SCREWS)
                        translate([p[0], p[1], z_bot - 0.1])
                            cylinder(d = well_od, h = bot_t - z_bot + 0.1);
                }
            }

            // 9 screw channels with 45-deg self-supporting cone for standard M3x8..10 screws
            for (p = LID_SCREWS) {
                translate([p[0], p[1], cone_top - 0.1])
                    cylinder(d = screw_d, h = bot_t - cone_top + 1.0);
                translate([p[0], p[1], cone_bot])
                    cylinder(d1 = well_id, d2 = screw_d, h = cone_h);
                translate([p[0], p[1], z_bot - 0.5])
                    cylinder(d = well_id, h = cone_bot - z_bot + 0.55);
            }

            // Bottom intake ventilation slots under electronics only (speaker chamber stays sealed)
            for (vx = [22 : 9.5 : 130]) {
                translate([vx, 108.0, z_bot - 0.5])
                    linear_extrude(bot_t + 1.0)
                        rotate([0, 0, 90]) slot_2d(54.0, 3.8);
            }

            // Recesses for 4x 12 mm silicone feet
            for (fx = [26, W - 26], fy = [24, D - 24])
                translate([fx, fy, z_bot - 0.1]) cylinder(d = 12.4, h = 0.7);
        }
    }
}

// ============================================================================
// PART 3: INTERNAL ELECTRONICS BRIDGE (pcb_bridge — Black PLA Matte)
// ============================================================================
module part_pcb_bridge() {
    bx0 = 6.5;   by0 = 60.5;
    bw  = 137.0; bd  = 91.0;

    difference() {
        union() {
            difference() {
                translate([bx0, by0, -BRIDGE_T]) linear_extrude(BRIDGE_T) rrect(bw, bd, 3.0);
                translate([15.0, 135.0, -BRIDGE_T - 0.5]) cube([68.0, 18.0, BRIDGE_T + 1.0]);
            }

            // PCB cradles: 2x ESP32-S3, MUX v599, MAX98357A, and 1000uF capacitor
            translate([16.0, 78.0, -BRIDGE_T - 3.6])
                open_edge_cradle(28.0, 56.3, wall_h = 4.0, corner_len = 5.5, open_ends = true);
            translate([52.0, 78.0, -BRIDGE_T - 3.6])
                open_edge_cradle(28.0, 56.3, wall_h = 4.0, corner_len = 5.5, open_ends = true);
            translate([90.0, 72.0, -BRIDGE_T - 3.6])
                open_edge_cradle(40.0, 27.5, wall_h = 4.0, corner_len = 5.0, open_ends = false);
            translate([90.0, 108.0, -BRIDGE_T - 3.6])
                open_edge_cradle(27.5, 28.5, wall_h = 4.0, corner_len = 5.0, open_ends = false);
            translate([124.0, 111.0, -BRIDGE_T - 3.6])
                open_edge_cradle(11.5, 22.0, wall_h = 4.0, corner_len = 4.0, open_ends = false);
        }

        // Alignment holes for top_shell bridge pins
        for (p = BRIDGE_PINS)
            translate([p[0], p[1], -BRIDGE_T - 0.5]) cylinder(d = 3.5, h = BRIDGE_T + 1);

        // Cooling cutouts under both ESP32-S3 boards
        for (ex = [16.0, 52.0])
            translate([ex + 6, 86.0, -BRIDGE_T - 1])
                linear_extrude(BRIDGE_T + 2) rrect(16.0, 40.0, 3.0);
    }
}

// ============================================================================
// PART 4: BLACK RAISED SPEAKER POD WITH LOUVER GRILLE (speaker_pod)
// ============================================================================
module speaker_raised_pod() {
    roof_t   = 2.2;
    collar_h = 2.0;
    inner_sq = 53.0;
    step_h   = COLLAR_H;

    union() {
        difference() {
            union() {
                hull() {
                    translate([0, 0, step_h])
                        linear_extrude(0.4) rrect(POD_OUTER, POD_OUTER, POD_R, center = true);
                    translate([0, 0, POD_H - 0.8])
                        linear_extrude(0.8) rrect(POD_OUTER - 2.8, POD_OUTER - 2.8, POD_R - 1.2, center = true);
                }
                linear_extrude(step_h + 0.4)
                    rrect(POD_OUTER - 2.0, POD_OUTER - 2.0, POD_R - 1.0, center = true);
                translate([0, 0, -collar_h])
                    linear_extrude(collar_h + 0.5)
                        rrect(SPK_CUT_SQ - 0.6, SPK_CUT_SQ - 0.6, 5.2, center = true);
            }

            translate([0, 0, -collar_h - 0.5])
                linear_extrude(POD_H - roof_t + collar_h + 0.5)
                    rrect(inner_sq, inner_sq, 4.2, center = true);

            translate([0, 0, POD_H - roof_t - 0.5])
                linear_extrude(roof_t + 1.5) louver_grille_2d();
        }

        // Center grille stiffening spine
        translate([-0.8, -23.5, POD_H - roof_t])
            cube([1.6, 47.0, 1.0]);

        // 4 speaker alignment pins
        for (sx = [-1, 1], sy = [-1, 1])
            translate([sx * SPK_BOLT / 2, sy * SPK_BOLT / 2, -0.5])
                cylinder(d = 3.5, h = POD_H - roof_t + 1.0);
    }
}

// ============================================================================
// PART 5: WHITE MATTE SPEAKER ACCENT COLLAR
// ============================================================================
module speaker_white_collar() {
    difference() {
        hull() {
            linear_extrude(0.6) rrect(COLLAR_OUT, COLLAR_OUT, COLLAR_R, center = true);
            translate([0, 0, COLLAR_H - 0.2])
                linear_extrude(0.2) rrect(COLLAR_OUT - 0.8, COLLAR_OUT - 0.8, COLLAR_R - 0.4, center = true);
        }
        translate([0, 0, -0.5])
            linear_extrude(COLLAR_H + 1.0)
                rrect(POD_OUTER - 1.5, POD_OUTER - 1.5, POD_R - 0.75, center = true);
    }
}

// ============================================================================
// PART 6: CALIBRATION PLATE + 2-COLOR TEST LABELS (calib_plate + calib_labels)
// Load both STLs together in slicer to test tolerances and 2-color flush swap in ~10 min
// ============================================================================
module calib_labels_3d(extra_bot = 0.0) {
    translate([70, 36.5, -extra_bot])
        linear_extrude(LABEL_DEPTH + extra_bot)
            mirror([0, 1, 0])
                text("BPM GROWL", size = LABEL_SIZE, font = LABEL_FONT,
                     halign = "center", valign = "center");
}

module part_calib_plate() {
    cw = 98.0; cd = 48.0;
    difference() {
        union() {
            linear_extrude(top_t) rrect(cw, cd, 3.0);
            translate([5, 28, 0]) cube([38, 15, 7.5]);
        }
        // Row 1: EC11 + tab, Pot + tab, Toggle, 12mm Button/USB-C, Countersunk M3 screw
        translate([13, 14, -1]) cylinder(d = d_enc, h = top_t + 2);
        translate([13, 14 + 5.8, top_t - 0.7]) cube([2.8, 2.2, 1.6], center = true);

        translate([34, 14, -1]) cylinder(d = d_pot, h = top_t + 2);
        translate([34 + 8.0, 14, top_t - 1.05]) cube([1.8, 2.6, 2.3], center = true);

        translate([53, 14, -1]) cylinder(d = d_tog, h = top_t + 2);
        translate([71, 14, -1]) cylinder(d = d_btn, h = top_t + 2);
        translate([89, 14, -0.5]) cylinder(d = screw_d, h = top_t + 1);
        translate([89, 14, -0.1]) cylinder(d1 = csink_d, d2 = screw_d, h = 1.6);

        // Brass insert / pilot hole test diameters (4.4 / 4.6 / 2.8 mm)
        translate([12, 35.5, 1.5]) cylinder(d = 4.4, h = 7.0);
        translate([24, 35.5, 1.5]) cylinder(d = 4.6, h = 7.0);
        translate([36, 35.5, 1.5]) cylinder(d = 2.8, h = 7.0);

        // Test slot for white logo dash peg (on PEI face)
        translate([70, 26.5, -0.2])
            linear_extrude(1.8) rrect(5.4, 1.9, 0.5, center = true);

        // 2-color flush text cutout (matches calib_labels.stl)
        calib_labels_3d(extra_bot = 0.2);
    }
}

// ============================================================================
// MOCK HARDWARE & X-RAY VISUALIZATION
// ============================================================================
module mock_knob(d = 16.0, h = 15.5, col = "#D1D5DB") {
    color(col) cylinder(d = d, h = h);
    color("#111827") translate([0, d/2 - 2.5, h - 0.2]) cube([1.8, 5.0, 0.8], center = true);
}
module mock_toggle() {
    color("#9CA3AF") {
        cylinder(d = 8.0, h = 3.5);
        translate([0, 0, 3]) rotate([16, 0, 0]) cylinder(d1 = 3.0, d2 = 2.3, h = 10.5);
    }
}
module mock_button(col = "#22C55E") {
    color("#9CA3AF") cylinder(d = 15.0, h = 2.2);
    color(col) translate([0, 0, 2.2]) cylinder(d = 11.2, h = 2.2);
}

module render_mock_hardware(xray = false) {
    scr_z = H - (top_t - DISP_RECESS);
    color("#09131C") translate([DISP_POS[0], DISP_POS[1], scr_z - 0.6])
        cube([40.0, 30.0, 1.0], center = true);
    color("#22D3EE") translate([DISP_POS[0], DISP_POS[1] + 8, scr_z - 0.05])
        cube([32.0, 4.0, 0.2], center = true);
    color("#38BDF8") for (bx = [-12 : 6 : 12])
        translate([DISP_POS[0] + bx, DISP_POS[1] - 5, scr_z - 0.05])
            cube([3.5, 8 + abs(bx)*0.3, 0.2], center = true);

    for (cx = CMD_X) translate([cx, CMD_Y, H]) mock_toggle();
    translate([VOL_POS[0], VOL_POS[1], H]) mock_knob(20.0, 16.0, "#F3F4F6");

    for (ry = ROW_Y) {
        for (ex = ENC_X) translate([ex, ry, H]) mock_knob();
        for (tx = TOG_X) translate([tx, ry, H]) mock_toggle();
        translate([EQ_X, ry, H]) mock_knob(15.0, 14.5, "#F3F4F6");
    }

    for (bp = BTN_BRAIN) translate([bp[0], bp[1], H]) mock_button("#22C55E");
    for (bp = BTN_SOUND) translate([bp[0], bp[1], H]) mock_button("#3B82F6");
    for (bp = BTN_FX)    translate([bp[0], bp[1], H]) mock_button("#EF4444");

    if (xray) {
        color([0.75, 0.78, 0.82, 0.65])
            translate([DISP_POS[0] + DISP_PCB_SHIFT_X, DISP_POS[1], scr_z - 1.5])
                cube([47.0, 35.0, 3.0], center = true);
        color([0.1, 0.55, 0.9, 0.65])
            translate([DISP_POS[0] + DISP_PCB_SHIFT_X, DISP_POS[1], scr_z - 4.5])
                cube([DISP_PCB_W, DISP_PCB_H, 3.0], center = true);

        color([0.15, 0.17, 0.22, 0.75])
            translate([SPK_POS[0], SPK_POS[1], H + POD_H - 2.2 - 29.0])
                cylinder(d = 50.0, h = 29.0);
        color([0.1, 0.85, 0.35, 0.7]) {
            translate([16.0, 78.0, BRIDGE_Z - BRIDGE_T - 5.0]) cube([28.0, 56.3, 5.0]);
            translate([52.0, 78.0, BRIDGE_Z - BRIDGE_T - 5.0]) cube([28.0, 56.3, 5.0]);
        }
        color([0.98, 0.80, 0.08, 0.55]) {
            translate([19.0, 72.0, BRIDGE_Z - BRIDGE_T - 4.0]) cube([22.0, 6.0, 3.0]);
            translate([55.0, 72.0, BRIDGE_Z - BRIDGE_T - 4.0]) cube([22.0, 6.0, 3.0]);
            translate([24.0, 134.3, BRIDGE_Z - BRIDGE_T - 5.5]) cube([12.0, 26.0, 6.0]);
            translate([60.0, 134.3, BRIDGE_Z - BRIDGE_T - 5.5]) cube([12.0, 26.0, 6.0]);
        }
        color([0.65, 0.25, 0.9, 0.7]) {
            translate([90.0,  72.0, BRIDGE_Z - BRIDGE_T - 6.0]) cube([40.0, 27.5, 6.0]);
            translate([90.0, 108.0, BRIDGE_Z - BRIDGE_T - 8.0]) cube([27.5, 28.5, 8.0]);
            translate([129.8, 111.0, BRIDGE_Z - BRIDGE_T - 5.5]) rotate([-90, 0, 0]) cylinder(d = 10.5, h = 20.0);
        }
        color([0.95, 0.5, 0.1, 0.65])
            translate([USBC_X, D - wall - 22.0, USBC_Z]) rotate([-90, 0, 0]) cylinder(d = 15.0, h = 22.0);
        color([1.0, 0.2, 0.2, 0.35])
            for (bp = concat(BTN_BRAIN, BTN_SOUND, BTN_FX))
                translate([bp[0], bp[1], H - top_t - 20.0]) cylinder(d = 12, h = 20.0);
        color([0.2, 0.7, 1.0, 0.35])
            for (ry = ROW_Y, ex = ENC_X)
                translate([ex, ry, H - top_t - 10.0]) cylinder(d = 11.5, h = 10.0);
    }
}

// ============================================================================
// ASSEMBLY VIEW & BAMBU LAB P1S PLATE ORIENTATIONS (0 SUPPORTS)
// ============================================================================
module render_assembly(explode = 0, xray = false) {
    a_b = xray ? 0.30 : 1.0;

    color([0.11, 0.12, 0.14, a_b])
    translate([0, 0, -explode * 1.1])
        part_bottom_lid();

    color([0.24, 0.26, 0.30, xray ? 0.85 : 1.0])
    translate([0, 0, BRIDGE_Z - explode * 0.55])
        part_pcb_bridge();

    color([0.14, 0.15, 0.17, a_b])
        part_top_shell();

    if (LABEL_MODE == "flush_inlay") {
        color([0.95, 0.96, 0.98, xray ? 0.4 : 1.0])
            panel_graphics_3d(extra_top = 0.04);
    }

    color([0.15, 0.16, 0.19, xray ? 0.45 : 1.0])
    translate([SPK_POS[0], SPK_POS[1], H + explode * 0.95])
        speaker_raised_pod();

    color([0.95, 0.96, 0.97, xray ? 0.55 : 1.0]) {
        translate([SPK_POS[0], SPK_POS[1], H + explode * 0.65])
            speaker_white_collar();
        for (b = TRIM_BARS)
            translate([b[0], b[1], H + explode * 0.55])
                white_trim_bar(b[2], vertical = b[3]);
    }

    if (SHOW_MOCK_HARDWARE && explode == 0) {
        render_mock_hardware(xray = xray);
    }

    if (SHOW_P1S_BED && explode == 0) {
        color([0.4, 0.65, 0.95, 0.25])
        translate([-4, -14, -LID_AIR_GAP - 0.6])
            difference() {
                cube([256, 256, 0.5]);
                translate([2, 2, -0.5]) cube([252, 252, 1.5]);
            }
    }
}

// ============================================================================
// ENTRY POINT
// ============================================================================
if (PART_TO_RENDER == "assembly") {
    translate([-W/2, -D/2, 0]) render_assembly(explode = 0, xray = false);
}
else if (PART_TO_RENDER == "xray") {
    translate([-W/2, -D/2, 0]) render_assembly(explode = 0, xray = true);
}
else if (PART_TO_RENDER == "exploded") {
    translate([-W/2, -D/2, 0]) render_assembly(explode = 34, xray = false);
}
else if (PART_TO_RENDER == "top_shell") {
    // Plate 1 (Black Matte, face-down on PEI, 0 supports)
    translate([0, D, H]) rotate([180, 0, 0]) part_top_shell();
}
else if (PART_TO_RENDER == "labels_inlay") {
    // Plate 1 (White Matte — drag into slicer TOGETHER with top_shell.stl as one object)
    translate([0, D, H]) rotate([180, 0, 0]) panel_graphics_3d(extra_top = 0.0);
}
else if (PART_TO_RENDER == "bottom_lid") {
    // Plate 2 (Black Matte, bottom-down on PEI, 0 supports)
    translate([LID_AIR_GAP > 0.1 ? -bevel : -lid_in,
               LID_AIR_GAP > 0.1 ? -bevel : -lid_in,
               LID_AIR_GAP > 0.1 ? LID_AIR_GAP : 0])
        part_bottom_lid();
}
else if (PART_TO_RENDER == "black_parts") {
    // Plate 3 (Black Matte: speaker_pod face-down + pcb_bridge cradles-up)
    translate([38, 38, POD_H]) rotate([180, 0, 0]) speaker_raised_pod();
    translate([1.5, 231.5, 0]) rotate([180, 0, 0]) part_pcb_bridge();
}
else if (PART_TO_RENDER == "white_decor") {
    // Plate 4 (White Matte: speaker collar + 2 logo dashes, face-down, ~5 min)
    translate([38, 38, COLLAR_H]) rotate([180, 0, 0]) speaker_white_collar();
    translate([24, 82, BAR_H])    rotate([180, 0, 0]) white_trim_bar(27.0, vertical = false);
    translate([52, 82, BAR_H])    rotate([180, 0, 0]) white_trim_bar( 9.0, vertical = false);
}
else if (PART_TO_RENDER == "speaker_pod") {
    translate([38, 38, POD_H]) rotate([180, 0, 0]) speaker_raised_pod();
}
else if (PART_TO_RENDER == "pcb_bridge") {
    translate([-6.5, 151.5, 0]) rotate([180, 0, 0]) part_pcb_bridge();
}
else if (PART_TO_RENDER == "calib_plate") {
    part_calib_plate();
}
else if (PART_TO_RENDER == "calib_labels") {
    calib_labels_3d(extra_bot = 0.0);
}