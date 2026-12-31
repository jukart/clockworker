# Clockworker case

About 95 mm wide and 125 mm tall. `clockworker_case.scad` is the editable model, `stl/` holds the parts
in print orientation, and `build.sh` exports them again after a change.

| File | Colour | Notes |
|---|---|---|
| front, rear | orange | 3 walls, 20 % infill |
| hat, badge | white, like a site manager (or yellow) | 15 % infill; the badge frames the light sensor opening |
| head, hands, bum | skin | 15 % infill |
| trousers | blue | glue on over the speaker holes |
| boots, moustache | brown | **boots: 100 % infill**, the weight keeps him upright |
| belt, pupils | black | |
| eyes | white | |
| pins | any | hold the head |
| radio | black | holds the touch pen, which becomes its antenna; glue it to his side |
| base | any, e.g. grey | optional: he slides onto its two rails; 104 x 106 mm |
| fit_test | any | a short piece of slot and rail, to try the fit first |

PLA, 0.2 mm layers, no supports.

### With five colours

Orange, white, skin, blue and black are enough:

- Print the boots (still with 100 % infill) and the moustache in black instead of brown.
- With a yellow hat and no white: leave out `eyes` and `pupils` and glue on googly eyes.

Every part has a single colour, so no multi-colour printer is needed.

You also need: 4 screws M3 x 16 (not longer), super glue, rubber feet (under the base, or beside the slots in the soles) and, for the alarm,
an 8 ohm speaker, 20 mm round and at most 12 mm deep, on a cable with an MX1.25 2-pin plug (not JST SH, that is 1.0 mm).
For another size, up to 32 mm, change `speaker_d` at the top of the model, run `build.sh` and print `rear` and `trousers` again.

## Print first

Print `fit_test` and slide the two pieces together. Too tight or too loose: change `slide_gap` at the top of the
model and run `build.sh` again. Do this before the boots, they take the most plastic.

The radio is made for a touch pen 4 mm thick and 75 mm long, which goes in 42 mm deep. For another one change
`pen_d` and `pen_depth` at the top of the model and run `build.sh` again.

Print `front` and lay the board in it: the four holes, the USB opening and the small light sensor
opening must line up. Fit settings are at the
top of the model (`usb_y0`, `usb_y1`, `clearance`, `speaker_d`).

## Assembly

1. Glue the speaker into the ring inside `rear`, facing the holes. Plug it into SPEAK.
2. Lay the board in `front`, screen down, USB at the opening. Put `rear` on and screw it together from behind.
   Tighten gently: the screws cut their own thread.
3. Glue the head to the **rear half only**, with the two pins, so the case can still be opened. Add hat and face.
4. Glue on hands, badge, belt, trousers and bum. Press the body into the boots; add a drop of glue if loose.
   Do this with the boots on the base, so that both slots line up with the rails.
5. Glue the radio to his left side (right when seen from the front), antenna hole up and to the back, on the
   **rear half only**: its front edge just behind the seam, its lower end about 12 mm above the bottom of the body.
6. To put him on the base, place his heels at the front end of the rails and push him back until he stops.
   The slots get wider inside, so he cannot be lifted off or tip over; pull him forward to take him off.
   Two countersunk 3.6 mm holes let you screw the base to a shelf first.

The small hole at the back, next to the trousers, leads to the BOOT button (short press: play the next surprise; hold for 3 seconds: Wi-Fi reset).
The USB cable leaves on his right-hand side (left when seen from the front).
