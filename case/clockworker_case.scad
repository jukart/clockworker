// Clockworker case: a construction worker with the ESP32-2432S028R as his belly.
// Units: mm. Open in OpenSCAD and choose a part below, or run ./build.sh for all STLs.
//
// Board frame: origin = centre of the PCB, x = long edge (USB at -x), y = up,
// z = towards the viewer, back of the PCB at z = 0.

part = "all"; // [all, front, rear, head, hat, eyes, pupils, moustache, hands, belt, bum, trousers, boots, pins, badge, base, radio, fit_test]
placed = false;     // true: export a part where it sits in the assembly (for checks)

/* [Fit: change these if something is tight or loose] */
clearance = 0.25;   // gap between parts that plug together
speaker_d = 20;     // diameter of the round speaker
screw_pilot = 2.6;  // M3 screwing straight into plastic; use 4.1 for heat-set inserts
usb_y0 = -9.5;      // USB opening, wide enough for micro-USB and USB-C boards
usb_y1 = 17.3;
slide_gap = 0.25;   // gap on each side between the rails of the base and the slots in the soles
pen_d = 4;          // thickness of the touch pen
pen_depth = 42;     // how deep it goes into the radio; the rest is the antenna
tilt = 10;          // how far he leans back, degrees

/* [Hidden] */
$fn = $preview ? 40 : 72;
hole_x = 39; hole_y = 21;                 // mounting holes: 78 x 42
face_in = 6.2; face_out = 8.7;            // 1 mm of air above the touch panel
split = -8; back_in = -19.5; back_out = -22;
body = [-47.3, 47.3, -37.5, 28.5];        // extra room below for the speaker plug
cav = [-44.3, 43.6, -34.5, 25.5];
win = [2.6, 0, 60.9, 46.2];               // screen window: centre and size
boot_btn = [29.65, -20.2];
ldr = [38.15, 13.65, 4, 6.5];              // light sensor opening: centre and size
spk = [0, -15.5];                          // behind the trousers with the whole speaker
head_z = -7.5; pin_z = -13; // the head is fixed to the back only, so the case still opens
bum_y = -11; waist = -1;
boot_x = 27; boot_lift = 9; body_shift = -12;

slot = [5, 8, 3]; slot_end = -30;          // half width at the sole and inside, depth; closed end near the toes
base_size = [104, 106, 4];

ORANGE = "#f0642c"; SKIN = "#f2b98a"; WHITE = "#f2f2ee"; BLUE = "#4a66c4"; BROWN = "#5a3a24"; DARK = "#26262e";

module outline(b, r) { translate([(b[0] + b[1]) / 2, (b[2] + b[3]) / 2]) offset(r) square([b[1] - b[0] - 2 * r, b[3] - b[2] - 2 * r], center = true); }
module slab(z0, z1) { translate([0, 0, z0]) linear_extrude(z1 - z0) children(); }
module at_holes() { for (x = [-1, 1], y = [-1, 1]) translate([x * hole_x, y * hole_y]) children(); }

// ---- Case --------------------------------------------------------------------
module front() {
  difference() {
    union() {
      difference() {
        hull() {
          slab(split, face_out - 1.5) outline(body, 8);
          slab(split, face_out) offset(-1.5) outline(body, 8);
        }
        slab(split - 1, face_in) outline(cav, 4);
      }
      slab(1.6, face_in + 0.1) at_holes() circle(d = 7);
    }
    hull() { // bevelled window
      translate([win[0], win[1], face_in - 0.1]) linear_extrude(0.5) square([win[2], win[3]], center = true);
      translate([win[0], win[1], face_out]) linear_extrude(0.1) square([win[2] + 3.4, win[3] + 3.4], center = true);
    }
    slab(0, 7.4) at_holes() circle(d = screw_pilot);
    slab(face_in - 1, face_out + 1) translate([ldr[0], ldr[1]]) square([ldr[2], ldr[3]], center = true);
    translate([body[0] - 1, usb_y0, split - 1]) cube([8, usb_y1 - usb_y0, 2.7 - split + 1]);
  }
}

module grille() { // only where the trousers are, so the sound comes out of them
  for (i = [-6 : 6], j = [-6 : 6]) { // and only inside the speaker ring, so no sound leaks past the speaker
    p = [i * 3.6 + (j % 2) * 1.8, spk[1] + j * 3.1];
    if (norm(p - spk) < speaker_d / 2 - 2.2 && p[1] < waist - 4 && abs(p[0]) > 1.7) translate(p) circle(d = 2.2, $fn = 16);
  }
}

module rear() {
  difference() {
    union() {
      difference() {
        hull() {
          slab(back_out + 1.5, split) outline(body, 8);
          slab(back_out, split) offset(-1.5) outline(body, 8);
        }
        slab(back_in, split + 1) outline(cav, 4);
      }
      slab(back_in - 0.1, -6.5) at_holes() circle(d = 9.2);
      // slim tips beside the connectors, thinnest next to the RESET button
      slab(-7, 0) for (x = [-1, 1], y = [-1, 1]) translate([x * hole_x, y * hole_y]) circle(d = x > 0 && y < 0 ? 5.4 : 6.4);
      difference() { // lip that keys into the front
        difference() {
          union() {
            slab(split - 4, split) offset(0.5) outline(cav, 4);
            slab(split - 0.1, split + 2) offset(-clearance) outline(cav, 4);
          }
          slab(split - 1, split + 3) offset(-clearance - 1.5) outline(cav, 4);
          hull() { // 45 degree slope underneath, so it prints without support
            slab(split - 4.1, split - 4) offset(0.6) outline(cav, 4);
            slab(split - 1.1, split - 0.9) offset(-clearance - 1.5) outline(cav, 4);
          }
        }
        translate([body[0], usb_y0 - 1, split]) cube([10, usb_y1 - usb_y0 + 2, 9]);
      }
      // fills the lower part of the USB opening
      translate([body[0] + 0.3, usb_y0 + clearance, split - 0.5]) cube([2.7, usb_y1 - usb_y0 - 2 * clearance, 2.6]);
      // speaker ring
      slab(back_in - 0.1, back_in + 3) translate(spk) difference() {
        circle(d = speaker_d + 4);
        circle(d = speaker_d + 0.6);
        for (a = [45, 225]) rotate(a) translate([0, -3]) square([40, 6]); // wire gaps
      }
    }
    slab(back_out - 1, 1) at_holes() circle(d = 3.4);
    slab(back_out - 1, -9.3) at_holes() circle(d = 6.4);
    slab(back_out - 1, back_in + 0.5) grille();
    slab(back_out - 1, back_in + 1) translate(boot_btn) circle(d = 6);
    for (x = [-12, 12]) translate([x, body[3] + 1, pin_z]) rotate([90, 0, 0]) cylinder(d = 5 + clearance, h = 5);
    translate([0, 13.5, back_out + 0.6]) rotate([0, 180, 0]) linear_extrude(2)
      text("BAUSTELLE", size = 8.5, font = "Arial:style=Bold", halign = "center");
  }
}

// ---- Head (printed standing, face towards -y) -----------------------------------
module oval(w, d) { resize([w, d]) circle(d = 10); }
module head() {
  difference() {
    union() {
      difference() {
        hull() {
          linear_extrude(0.1) oval(42, 24);
          translate([0, 0, 8]) linear_extrude(10) oval(50, 29);
          translate([0, 0, 25.9]) linear_extrude(0.1) oval(47, 28);
        }
        translate([-50, -62, -1]) cube([100, 50, 40]); // flat face for the glued parts
      }
      for (x = [-1, 1]) translate([x * 24.5, 1, 14]) scale([0.7, 0.8, 1.1]) sphere(5);
      translate([0, -12.5, 11.6]) scale([1.05, 1, 1]) sphere(4.5);
      translate([0, 0, 25]) cylinder(d = 10, h = 7);
    }
    for (x = [-7.2, 7.2]) translate([x, -11, 19.8]) rotate([90, 0, 0]) cylinder(d = 11.4, h = 5);
    for (x = [-12, 12]) translate([x, head_z - pin_z, -0.1]) cylinder(d = 5 + clearance, h = 8);
  }
}

module hat() {
  module dome(g) { scale([27 + g, 17.5 + g, 20 + g]) intersection() { sphere(1); translate([-2, -2, 0]) cube(4); } }
  difference() {
    union() {
      linear_extrude(2.6) { oval(62, 40); translate([0, -9]) oval(46, 38); } // brim and visor
      translate([0, 0, 2.5]) {
        dome(0);
        intersection() { dome(1.6); union() { cube([6, 90, 90], center = true); for (x = [-13, 13]) translate([x, 0, 0]) cube([3, 90, 90], center = true); } }
      }
    }
    translate([0, 0, -0.1]) cylinder(d = 10 + 2 * clearance, h = 7.4);
  }
}

module eye() { // looking down at the clock
  difference() {
    union() { cylinder(d = 11, h = 2); translate([0, 0, 2]) scale([1, 1, 0.6]) intersection() { sphere(d = 11); translate([-9, -9, 0]) cube(18); } }
    translate([0, -2.2, 3]) cylinder(d = 4.4, h = 5);
  }
}
module pupil() { cylinder(d = 4.1, h = 2.2); }
module moustache() {
  difference() {
  intersection() {
    for (s = [-1, 1]) hull() {
      translate([s * 4, 0, 0]) scale([1, 0.8, 0.8]) sphere(4.6);
      translate([s * 13, 1.8, 0]) scale([1, 1, 1.2]) sphere(1.5);
    }
    translate([-30, -30, 0]) cube(60);
  }
  translate([0, 7.6, 0.5]) sphere(4.9); // room for the nose
  }
}

// ---- Front decoration, flat backs -------------------------------------------------
module hand() { // fingers point to +x, 12 mm of room on the bezel
  intersection() {
    union() {
      for (i = [0 : 3]) hull() {
        translate([3, i * 5.4, 0]) sphere(3);
        translate([i == 0 || i == 3 ? 7.6 : 8.8, i * 5.4, 0]) sphere(2.9);
      }
      hull() { translate([2.4, 0, 0]) sphere(2.4); translate([2.4, 16.2, 0]) sphere(2.4); }
    }
    translate([-30, -30, 0]) cube(80);
  }
}
module badge() { // site pass around the light sensor opening, with a clip on top
  linear_extrude(1.6) difference() {
    union() { offset(0.5) square([ldr[2] + 1.4, ldr[3] + 1.6], center = true); translate([0, ldr[3] / 2 + 1]) square([3, 2.4], center = true); }
    square([ldr[2], ldr[3]], center = true);
  }
}
module belt() {
  linear_extrude(1.6) translate([-44, -2.8]) square([88, 5.6]);
  linear_extrude(2.8) difference() { offset(1) square([13, 7], center = true); square([8.5, 3.6], center = true); }
}

// ---- The view from behind -----------------------------------------------------------
module cheeks(g) { for (x = [-1, 1]) translate([x * 10.5, bum_y, 0]) scale([13 + g, 16 + g, 9 + g]) sphere(1, $fn = 96); }
module above(z = 0) { translate([-100, -100, z]) cube(200); }
module bum() { intersection() { cheeks(0); above(); translate([-50, waist + 0.1, -1]) cube(100); } }
module trousers() {
  difference() {
    intersection() {
      union() { cheeks(1.3); intersection() { cheeks(2.3); translate([-50, waist - 3.5, -1]) cube([100, 3.5, 50]); } }
      above();
      translate([-50, waist - 100, -1]) cube(100);
    }
    translate([0, 0, -1]) linear_extrude(40) grille();
  }
}

// ---- Boots (world frame: z up, he looks towards -y) -----------------------------------
module to_world() { translate([0, body_shift, boot_lift]) rotate([-tilt, 0, 0]) rotate([90, 0, 0]) translate([0, -body[2], 0]) children(); }
module section(half0, half1, z0, z1, y) { translate([0, y, 0]) rotate([90, 0, 0]) linear_extrude(0.01) polygon([[-half0, z0], [half0, z0], [half1, z1], [-half1, z1]]); }
module sole_slot() { // wider inside than at the sole, open at the heel only
  hull() for (y = [slot_end, 60]) section(slot[0], slot[1], 0, slot[2], y);
  translate([-slot[0], slot_end, -1]) cube([2 * slot[0], 60 - slot_end, 1.01]);
}
module rail(y0 = slot_end + 0.2, y1 = 38) { // fits the slot; the front end is slimmer to find its way in
  h = slot[2] - 0.3; a = slot[0] - slide_gap; b = a + (slot[1] - slot[0]) * h / slot[2];
  hull() { section(a - 1.5, b - 1.5, 0, h - 0.5, y0); for (y = [y0 + 5, y1]) section(a, b, 0, h, y); }
  translate([-a + 1.5, y0, -0.5]) cube([2 * a - 3, y1 - y0, 0.6]); // joins it to the plate
}
module base() { // counterpart: slide him on from the front
  difference() {
    translate([0, -3.5, -base_size[2]]) hull() {
      linear_extrude(base_size[2] - 1) offset(12) square([base_size[0] - 24, base_size[1] - 24], center = true);
      linear_extrude(base_size[2]) offset(11) square([base_size[0] - 24, base_size[1] - 24], center = true);
    }
    for (y = [-36, 29]) translate([0, y, -base_size[2]]) { // countersunk, to screw it to a shelf
      translate([0, 0, -1]) cylinder(d = 3.6, h = 10);
      translate([0, 0, base_size[2] - 2]) cylinder(d1 = 3.6, d2 = 7.8, h = 2.1);
    }
  }
  for (x = [-1, 1]) translate([x * boot_x, 0, 0]) rail();
}
module fit_test() { // a short piece of slot and rail, to try the fit first
  translate([-14, 0, 0]) difference() { translate([-12, -10, 0]) cube([24, 20, 5]); translate([0, 23, 0]) sole_slot(); }
  translate([14, 0, 0]) { translate([-12, -10, 0]) cube([24, 24, 2]); translate([0, 0, 2]) rail(-9, 12); }
}
module boot() { // the one at +x
  difference() {
    intersection() {
      union() {
        translate([boot_x, 0, 0]) {
          hull() for (y = [-32, 25]) translate([0, y, 0]) cylinder(r = 18.5, h = 3.5);          // sole
          hull() { translate([0, -31, 3]) scale([17, 18, 13]) sphere(1); translate([0, 0, 3]) scale([16, 18, 13]) sphere(1); } // toe cap
          hull() { translate([0, 0, 3]) cylinder(r = 16, h = 4); translate([0, 24, 3]) cylinder(r = 16.5, h = 6); }
          for (y = [-30, -24.5]) translate([-8, y, 16.1]) rotate([0, 90, 0]) cylinder(d = 2.6, h = 16); // laces
        }
        to_world() translate([boot_x - 17, body[2] - 15, back_out - 3.5]) cube([34, 21, face_out - back_out + 7]); // ankle
      }
      translate([-200, -200, 0]) cube(400);
    }
    to_world() slab(back_out - clearance, face_out + clearance) offset(clearance) outline(body, 8);
    to_world() translate([-50, -31.5, face_out - 1]) cube([100, 20, 3.2]); // room for the belt
    translate([boot_x, 0, 0]) sole_slot();
  }
}

// ---- Radio: holds the touch pen as its antenna (lies on the side that is glued on, top towards +y) ---
radio_size = [14, 42, 10];
module radio() {
  w = radio_size[0] / 2; h = radio_size[1]; t = radio_size[2]; hole = pen_d + 0.7; ax = w - 1.4 - hole / 2;
  difference() {
    union() {
      hull() {
        linear_extrude(t - 1.2) outline([-w, w, 0, h], 2);
        linear_extrude(t) offset(-1.2) outline([-w, w, 0, h], 2);
      }
      intersection() { // both reach down to the plate, so they print without support
        union() {
          translate([ax, h - 1, 0]) knob(hole / 2 + 1.4, 5, t / 2);  // foot of the antenna
          translate([-3.8, h - 1, 0]) knob(2.2, 4, t / 2 + 1);       // volume
        }
        translate([-w, 0, 0]) cube([2 * w, 100, t]);
      }
      translate([-w - 0.8, 23, 3]) cube([2, 11, 4]);                // talk button, seen from the front
      for (x = [-4, 0, 4], y = [20, 23.5]) translate([x, y, t - 0.1]) linear_extrude(0.8) offset(0.4) square([1.8, 1.2], center = true);
    }
    for (y = [4.5 : 2.6 : 16]) translate([-4.5, y, t - 0.8]) cube([9, 1.2, 2]); // loudspeaker
    translate([-4.5, 28, t - 0.8]) cube([9, 8, 2]);                              // display
    translate([ax, h + 4 - pen_depth, t / 2]) rotate([-90, 0, 0]) { cylinder(d = hole, h = 100); translate([0, 0, pen_depth - 1]) cylinder(d1 = hole, d2 = hole + 1.4, h = 1.1); }
    translate([ax, -1, t / 2]) rotate([-90, 0, 0]) cylinder(d = 2, h = 20); // to push out dirt
  }
}
module knob(r, len, z) { rotate([-90, 0, 0]) linear_extrude(len) hull() { translate([0, -z]) circle(r); translate([-r, -0.1]) square([2 * r, 0.1]); } }

// ---- Placement -----------------------------------------------------------------------
module on_top() { translate([0, body[3], head_z]) rotate([-90, 0, 0]) children(); }
module p_head() { on_top() head(); }
module p_hat() { on_top() translate([0, 0, 26]) hat(); }
module p_eyes() { on_top() for (x = [-7.2, 7.2]) translate([x, -11, 19.8]) rotate([90, 0, 0]) eye(); }
module p_pupils() { on_top() for (x = [-7.2, 7.2]) translate([x, -14, 17.6]) rotate([90, 0, 0]) pupil(); }
module p_moustache() { on_top() translate([0, -12, 4]) rotate([90, 0, 0]) moustache(); }
module p_hands() { for (m = [0, 1]) mirror([m, 0, 0]) translate([-47, -14, face_out]) hand(); }
module p_belt() { translate([0, -28.4, face_out]) belt(); }
module p_badge() { translate([ldr[0], ldr[1], face_out]) badge(); }
module p_radio() { translate([body[1], -25, -15.4]) rotate([0, 90, 0]) radio(); } // on the rear half only
module p_radio_pen() { // stand-in, 75 mm long
  translate([body[1] + 5, -25 + 46 - pen_depth, -15.4 - 5.6 + (pen_d + 0.7) / 2]) rotate([-90, 0, 0]) { cylinder(d1 = 1, d2 = pen_d, h = 8); translate([0, 0, 8]) cylinder(d = pen_d, h = 67); }
}
module p_back() { translate([0, 0, back_out]) rotate([0, 180, 0]) children(); }
module p_pins() { for (x = [-12, 12]) translate([x, body[3] - 2.8, pin_z]) rotate([-90, 0, 0]) pin(); }
module pin() { cylinder(d = 5 - clearance, h = 10); }
module p_boots() { rotate([-90, 0, 0]) rotate([tilt, 0, 0]) translate([0, -body_shift, -boot_lift]) boots_world(); }
module boots_world() { boot(); mirror([1, 0, 0]) boot(); }

module board() { // stand-in for the CYD
  color("#e8c800") slab(0, 1.6) difference() { outline([-43, 43, -25, 25], 4); at_holes() circle(d = 3.2); }
  color("#101014") slab(1.6, 5.2) square([69.2, 50], center = true);
  color("#14508f") slab(5.2, 5.3) translate([win[0], 0]) square([57.6, 43.2], center = true);
}

module assembly() {
  color(ORANGE) { front(); rear(); }
  board();
  color(SKIN) { p_head(); p_hands(); p_back() bum(); }
  color(WHITE) { p_hat(); p_badge(); }
  color(WHITE) p_eyes();
  color(DARK) { p_pupils(); p_belt(); p_radio(); }
  color(BROWN) { p_moustache(); }
  color(BLUE) p_back() trousers();
  color("#3a3a44") p_radio_pen();
}

if (part == "all") { to_world() assembly(); color(BROWN) boots_world(); color("#8a8d93") base(); }
else if (placed) {
  if (part == "front") front(); if (part == "rear") rear(); if (part == "board") board();
  if (part == "head") p_head(); if (part == "hat") p_hat(); if (part == "eyes") p_eyes();
  if (part == "pupils") p_pupils(); if (part == "moustache") p_moustache(); if (part == "hands") p_hands();
  if (part == "belt") p_belt(); if (part == "bum") p_back() bum(); if (part == "trousers") p_back() trousers();
  if (part == "pins") p_pins(); if (part == "badge") p_badge();
  if (part == "radio") p_radio(); if (part == "pen") p_radio_pen();
  if (part == "boots") translate([0, body[2], 0]) p_boots();
}
// Print orientation: everything lies flat, no supports
else if (part == "front") rotate([180, 0, 0]) translate([0, 0, -face_out]) front();
else if (part == "rear") translate([0, 0, -back_out]) rear();
else if (part == "head") head();
else if (part == "hat") hat();
else if (part == "eyes") for (x = [-8, 8]) translate([x, 0, 0]) eye();
else if (part == "pupils") for (x = [-5, 5]) translate([x, 0, 0]) pupil();
else if (part == "moustache") moustache();
else if (part == "hands") for (m = [0, 1]) mirror([m, 0, 0]) translate([4, 0, 0]) hand();
else if (part == "belt") belt();
else if (part == "badge") badge();
else if (part == "bum") bum();
else if (part == "trousers") trousers();
else if (part == "boots") boots_world();
else if (part == "base") translate([0, 0, base_size[2]]) base();
else if (part == "radio") radio();
else if (part == "fit_test") fit_test();
else if (part == "pins") for (x = [-5, 5]) translate([x, 0, 0]) pin();
