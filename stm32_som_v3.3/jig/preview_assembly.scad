// Assembly preview (cradle + PCB + J1 + hold-down bridge)
use <som_v33_j1_cradle.scad>;
use <som_v33_j1_holddown.scad>;

color([0.25, 0.55, 0.85]) cradle_base();

// Simulated flipped SOM PCB (60 x 54 x 1.6 mm)
color([0.12, 0.42, 0.22, 0.85])
translate([0, 0, 16.6])
    difference() {
        cube([60.0, 54.0, 1.6]);
        for (h = [[56,50],[4,50],[56,4],[8,3.2]])
            translate([h[0], h[1], -0.5]) cylinder(d=2.7, h=3.0, $fn=24);
    }

// Simulated J1 mezzanine connector (43.10 x 5.90 x 3.80 mm at Y=10.5)
color([0.15, 0.15, 0.18])
translate([30.0 - 43.1/2, 10.5 - 5.9/2, 18.2])
    cube([43.1, 5.9, 3.8]);

// Hold-down bridge in upright assembled position
color([0.92, 0.48, 0.15])
    holddown_bridge_upright();
