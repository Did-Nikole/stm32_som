// ============================================================================
// STM32 SOM v3.3 (REV 3.3r3) - J1 M2.5 Clamping Hold-Down Bridge (Part 2 of 2)
// ============================================================================
// Bolts onto the two side towers of som_v33_j1_cradle.scad using two standard
// M2.5 x 12..16 mm screws (same hardware as the SOM standoffs) into captive
// M2.5 hex nuts.
//
// Presses ONLY on the center 10 mm of J1's plastic housing (3.80 mm tall)
// while leaving 16.5 mm on both ends completely open for tack-soldering.
//
// Print upside-down on its flat top face (lay_flat_for_print = true): NO supports!
// ============================================================================

$fn = 48;

// Set true to orient upside-down on the print bed for support-free printing;
// set false to view in assembled upright position over the cradle.
lay_flat_for_print = true;

// --- Shared Geometry (must match som_v33_j1_cradle.scad) ---
pcb_w         = 60.0;
pcb_t         = 1.60;
base_t        = 2.6;
under_clear   = 14.0;
j1_y          = 10.5;

tower_x_off   = 5.5;
tower_w       = 9.0;

// --- J1 Connector Dimensions (exact from 10147520-144-SHLF.step) ---
j1_body_h     = 3.80;   // Housing height above B.Cu (mm)

// --- Bridge Parameters ---
bar_y         = 8.0;    // Beam Y width (wide enough for M2.5 screw heads)
bar_z         = 4.0;    // Top beam Z thickness (mm)
foot_x        = 10.0;   // Center contact width along J1 length (leaves 16.5 mm open each end)
foot_y        = 5.2;    // Center contact depth on J1's 5.9 mm top face (mm)
arch_clear_z  = 4.5;    // Vertical clearance above J1 ends for soldering iron access (mm)

m25_hole_d    = 2.85;   // M2.5 clearance hole (mm)
key_rib_w     = 4.0;    // Fits 4.4 mm alignment groove on cradle tower top
key_rib_h     = 0.9;    // Shallow locating key (stays clear of groove floor)

// Compute exact Z levels in assembled coordinates
pcb_top_z     = base_t + under_clear + pcb_t;
j1_top_z      = pcb_top_z + j1_body_h;
beam_bot_z    = j1_top_z + arch_clear_z;
beam_top_z    = beam_bot_z + bar_z;

x_left_ctr    = -tower_x_off;
x_right_ctr   = pcb_w + tower_x_off;
x_left        = x_left_ctr - tower_w/2;
x_right       = x_right_ctr + tower_w/2;

module holddown_bridge_upright() {
    cx = pcb_w / 2;

    difference() {
        union() {
            // Main spanning beam with integrated screw ears
            translate([x_left, j1_y - bar_y/2, beam_bot_z])
                cube([x_right - x_left, bar_y, bar_z]);

            // Shallow alignment keys on left/right underside (engage cradle tower grooves)
            translate([x_left + 0.3, j1_y - key_rib_w/2, beam_bot_z - key_rib_h])
                cube([tower_w - 0.6, key_rib_w, key_rib_h + 0.5]);

            translate([x_right - tower_w + 0.3, j1_y - key_rib_w/2, beam_bot_z - key_rib_h])
                cube([tower_w - 0.6, key_rib_w, key_rib_h + 0.5]);

            // Center pressure foot touching ONLY the middle 10 mm of J1's top face
            translate([cx - foot_x/2, j1_y - foot_y/2, j1_top_z])
                cube([foot_x, foot_y, beam_bot_z - j1_top_z + 0.5]);
        }

        // Left & right M2.5 screw clearance holes
        translate([x_left_ctr, j1_y, beam_bot_z - key_rib_h - 1.0])
            cylinder(d = m25_hole_d, h = bar_z + key_rib_h + 2.0);

        translate([x_right_ctr, j1_y, beam_bot_z - key_rib_h - 1.0])
            cylinder(d = m25_hole_d, h = bar_z + key_rib_h + 2.0);
    }
}

if (lay_flat_for_print) {
    // Flip 180 deg around X so the completely flat top beam sits on Z = 0 (zero supports!)
    rotate([180, 0, 0])
        translate([-pcb_w/2, -j1_y, -beam_top_z])
            holddown_bridge_upright();
} else {
    holddown_bridge_upright();
}
