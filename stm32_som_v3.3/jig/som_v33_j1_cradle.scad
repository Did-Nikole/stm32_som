// ============================================================================
// STM32 SOM v3.3 (REV 3.3r3) - J1 Mezzanine Soldering Cradle (Part 1 of 2)
// ============================================================================
// Holds the 60.0 x 54.0 mm SOM PCB upside-down (B.Cu facing UP, J1 at FRONT)
// registered on mounting holes H1..H4 (2.7 mm holes, asymmetric H4 poka-yoke),
// with 14 mm open clearance underneath for F.Cu components (J4, J6, J2, J5).
//
// Side towers include captive M2.5 hex nut slots (slide nuts in from outside)
// to lock Part 2 (Hold-Down Bridge) down with two M2.5 x 12..16 mm screws.
//
// Print flat as-oriented, NO supports required.
// ============================================================================

$fn = 48;

// --- Board & Connector Geometry (exact from stm32_som_v3.3.kicad_pcb) ---
pcb_w          = 60.0;   // X (mm)
pcb_h          = 54.0;   // Y (mm)
pcb_t          = 1.60;   // Standard 4-layer PCB thickness (mm)

// Flipped coordinates (B.Cu UP, J1 at front Y = 10.5 mm):
//   H1 (F.Cu top-left)     -> back-right  (56.0, 50.0)
//   H2 (F.Cu top-right)    -> back-left   ( 4.0, 50.0)
//   H3 (F.Cu bottom-left)  -> front-right (56.0,  4.0)
//   H4 (F.Cu bottom-right) -> front-left  ( 8.0,  3.2)  [asymmetric key]
holes = [
    [56.0, 50.0],
    [ 4.0, 50.0],
    [56.0,  4.0],
    [ 8.0,  3.2]
];

j1_y           = 10.5;   // J1 centerline Y (mm from front edge)
j1_body_h      = 3.80;   // J1 housing height above B.Cu (mm)

// --- Cradle Parameters ---
base_t         = 2.6;    // Bottom frame thickness (mm)
frame_rim      = 6.5;    // Outer frame bar width (mm)
under_clear    = 14.0;   // Clearance under F.Cu for J4 SWD pins & J6 (mm)
post_od        = 6.2;    // Corner standoff outer diameter (mm)
pin_od         = 2.40;   // Locating pin diameter for 2.70 mm PCB holes (mm)
pin_h          = 2.4;    // Locating pin height above PCB seat (mm)

// --- Side Clamp Towers (M2.5 screw + captive ISO 4032 M2.5 hex nut) ---
pcb_top_z      = base_t + under_clear + pcb_t;
j1_top_z       = pcb_top_z + j1_body_h;
arch_clear_z   = 4.5;    // Clearance under bridge beam above J1 ends (mm)

tower_x_off    = 5.5;    // Tower center distance outside PCB left/right edges (mm)
tower_w        = 9.0;    // Tower X width (mm)
tower_d        = 11.0;   // Tower Y depth centered on j1_y (mm)
// Tower top sits 0.6 mm below bridge underside so tightening M2.5 screws clamps J1
tower_h        = j1_top_z + arch_clear_z - 0.6;

m25_hole_d     = 2.85;   // M2.5 clearance hole (mm)
m25_nut_af     = 5.30;   // Captive M2.5 hex nut slot width across flats (5.0 + 0.3 fit)
m25_nut_h      = 2.35;   // Captive M2.5 hex nut slot height (2.0 + 0.35 fit)
nut_slot_z     = tower_h - 6.0;  // 6 mm of solid plastic above nut for strong clamping

// Alignment notch on top of tower to locate Part 2 bridge cleanly
key_slot_w     = 4.4;    // Y width of alignment groove on tower top (mm)
key_slot_d     = 1.2;    // Z depth of alignment groove (mm)

module rounded_rect_2d(w, h, r) {
    offset(r = r) offset(delta = -r) square([w, h]);
}

module locating_post(x, y) {
    translate([x, y, 0]) {
        // Main standoff pillar fused from z=0 through base
        cylinder(d = post_od, h = base_t + under_clear);
        // Fillet gusset at base
        translate([0, 0, base_t - 0.2])
            cylinder(d1 = post_od + 2.4, d2 = post_od, h = 2.2);
        // Locating pin with lead-in chamfer
        translate([0, 0, base_t + under_clear - 0.1]) {
            cylinder(d = pin_od, h = pin_h - 0.5);
            translate([0, 0, pin_h - 0.5])
                cylinder(d1 = pin_od, d2 = pin_od - 0.7, h = 0.6);
        }
    }
}

module clamp_tower(side) {
    // side = -1 (left) or +1 (right)
    cx = (side < 0) ? (-tower_x_off) : (pcb_w + tower_x_off);
    difference() {
        translate([cx - tower_w/2, j1_y - tower_d/2, 0])
            cube([tower_w, tower_d, tower_h]);

        // Vertical M2.5 screw clearance bore (deep enough for M2.5 x 12..16 mm screws)
        translate([cx, j1_y, nut_slot_z - 6.0])
            cylinder(d = m25_hole_d, h = tower_h - (nut_slot_z - 6.0) + 1.0);

        // Side-entry captive M2.5 hex nut slot (opens to outer X face)
        slot_x_start = (side < 0) ? (cx - tower_w/2 - 0.5) : (cx - m25_nut_af/2);
        slot_len_x   = tower_w/2 + m25_nut_af/2 + 0.5;
        translate([slot_x_start, j1_y - m25_nut_af/2, nut_slot_z])
            cube([slot_len_x, m25_nut_af, m25_nut_h]);

        // Shallow alignment groove on tower top for Part 2 bridge
        translate([cx - tower_w/2 - 0.2, j1_y - key_slot_w/2, tower_h - key_slot_d])
            cube([tower_w + 0.4, key_slot_w, key_slot_d + 0.5]);
    }
}

module cradle_base() {
    outer_pad = 3.0;
    difference() {
        union() {
            // Open perimeter base frame
            linear_extrude(height = base_t) {
                difference() {
                    translate([-outer_pad, -outer_pad])
                        rounded_rect_2d(pcb_w + 2*outer_pad, pcb_h + 2*outer_pad, 3.0);
                    translate([frame_rim, frame_rim])
                        rounded_rect_2d(pcb_w - 2*frame_rim, pcb_h - 2*frame_rim, 2.5);
                }
            }

            // Local pad around H4 (offset at x=8.0, y=3.2) so its pillar sits on solid base
            translate([8.0, 3.2, 0])
                cylinder(d = post_od + 3.0, h = base_t);

            // Base extensions out to the two side clamp towers
            for (side = [-1, 1]) {
                bx = (side < 0) ? (-tower_x_off - tower_w/2) : (pcb_w - 1.0);
                bw = tower_x_off + tower_w/2 + 1.5;
                translate([bx, j1_y - tower_d/2, 0])
                    cube([bw, tower_d, base_t]);
            }

            // 4 corner locating posts (H1..H4)
            for (h = holes) {
                locating_post(h[0], h[1]);
            }

            // Left & right M2.5 clamp towers for Part 2 hold-down bridge
            clamp_tower(-1);
            clamp_tower(1);
        }

        // Front orientation label engraved cleanly on front rim (clear of H4)
        translate([32, 0.2, base_t - 0.5])
            linear_extrude(height = 0.8)
                offset(r = 0.12) // Expands each stroke edge by 0.12 mm (+0.24 mm total width -> ~0.78 mm)
                    text("J1 FRONT (B.Cu UP)", size = 2.8, halign = "center", valign = "center",
                         font = "Liberation Sans:style=Bold");

    }
}

cradle_base();
