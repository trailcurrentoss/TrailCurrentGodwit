"""Parametric double-DIN enclosure for the Godwit head unit.

A generic ISO 7736 double-DIN chassis built around the UC-595 7" HDMI
panel, the Godwit 4-channel amplifier board and a single-board computer
(Raspberry Pi 5 by default; Radxa and Rockchip boards fit the same trays).

Every dimension lives in the `Design` spreadsheet. Sketch dimensions, pad
lengths and pattern counts are bound to its aliases, so a change is one
cell followed by a recompute.

Coordinates
    X across the unit, centred on the DIN axis (+X is the panel's
      connector side).
    Z up, centred on the DIN axis, so the chassis runs Z = -din_h/2 .. +din_h/2.
    Y into the dash: Y = 0 is the bezel front face, +Y towards the rear.

Parts (one PartDesign Body each)
    Bezel      front frame, screen window, UC-595 ear bosses, self-tap
               bosses for the chassis screws
    Chassis    178 x 100 DIN sleeve with front flange, tray channels,
               M5 side-bracket pads, vents, rear-plate posts
    TrayLower  slotted deck on the floor (amplifier)
    TrayUpper  slotted deck above the amplifier (SBC, buck converter), with
               wire pass-through slots along both long edges, front and rear
    Rail       slotted standoff rail; links of it sit on either tray
    RearPlate  Deutsch DTP4 (power), DTM8 (speakers), DTM6 (CAN) on a
               shelf, 2 dual USB-A mounts, 3.5 mm mic jack, SMA x3, vents
    RearPlateAviation  variant plate: round aviation connectors instead of
               the Deutsch shelf (concept; hidden)
    BezelDSI   variant bezel for the Elecrow 7in 800x480 DSI panel: same
               outline and chassis screws (five of six), picture centred.
               Deeper than Bezel (dsi_bez_d), growing forward: the panel is
               taller than the DIN opening, so it sits wholly in the bezel
    ClampDSI   clamp ring behind the DSI panel's PCB, screwed to BezelDSI
               (hidden with BezelDSI; swap both in for the UC-595 bezel)
    RearPlateRK3588  variant rear plate for the Seeed reComputer RK3588: its
               own ports open through the plate (Seeed's case openings), no
               USB-A mounts or mic jack, three SMAs beside the board (hidden)
    TrayUpperRK  variant upper tray (the RK platform): printed standoff
               bosses put the board's I/O edge flush against RearPlateRK3588,
               and a rear lip screws to the plate (hidden)

Mounting system
    Each tray has rows of X-running slots at row_p pitch. A board whose
    hole spacing along Y is a multiple of row_p (the amplifier's 80 mm is)
    takes standoffs straight in the slots. Anything else sits on two Rails:
    a rail bolts across two rows (it slides along X in the tray slots) and
    its own Y slot takes an M2.5 standoff anywhere along it, held by a
    screw coming up from the rail's underside channel. Two rails give any rectangular
    four-hole pattern up to about 100 x 90 mm.

Run inside FreeCAD, stage by stage (each stage is short so the GUI never
stalls):

    exec(open("<path>/build_double_din.py").read())
    doc = start("<path>/GodwitDoubleDin.FCStd")
    build_bezel(doc); build_chassis_shell(doc); build_chassis_inside(doc)
    build_chassis_vents(doc); build_tray(doc, "TrayLower")
    build_tray(doc, "TrayUpper"); build_rail(doc); build_rear_plate(doc)
    build_rear_housings(doc, plugin_dir)
    build_rear_plate(doc, "RearPlateAviation", aviation=True)
    add_refs(doc, amp_step, None, uc595_step)
    add_sbc(doc, q6a_step); add_buck(doc, buck_step)
    add_board_hardware(doc); add_panel_hardware(doc); add_rear_io(doc)
    add_deutsch(doc, deutsch_dir, plugin_dir); add_aviation(doc)
    build_bezel_dsi(doc); build_clamp_dsi(doc); add_dsi_variant(doc)
    build_tray(doc, "TrayUpperRK"); build_platform_rk(doc)
    build_rear_plate(doc, "RearPlateRK3588", rk3588=True)
    build_rear_housings(doc, plugin_dir, "RearPlateRK3588", "_RK", rk3588=True)
    add_recomputer(doc, recomputer_step); add_recomputer_hardware(doc)
    add_deutsch_rk(doc, deutsch_dir, plugin_dir); add_wiring_rk(doc); tidy(doc)

add_sbc and add_buck import the STEP through the GUI to keep its colours,
which takes about half a minute for the Q6A. q6a_step is Radxa's Dragon Q6A
3D model; buck_step is the generic buck module in the TrailCurrent KiCad
library (modules/AmazonBuckConverters.step).

Hardware (fit checks and renders, grouped under `Hardware`) needs the
Fasteners workbench. `deutsch_dir` is TrailCurrentCommonCADFiles/Deutsch-CAD,
which holds TE's receptacle and plug STEP files. `recomputer_step` is
TrailCurrentCommonCADFiles/SeeedReComputerRK/SeeedReComputerRK3588_Envelope.step
(or ..._RK3576_...: same outline, holes and heights).

Deutsch housings come from the TrailCurrent FreeCAD Tools workbench
(`deutsch_housing_geometry`), so `plugin_dir` is that workbench's folder.
"""

import math

import FreeCAD as App
import Part
import Sketcher

V = App.Vector
DOC_NAME = "GodwitDoubleDin"
SHEET = "Design"

# alias, value, note.  Rows that start with "#" are section headings.
PARAMS = [
    ("#", "Double-DIN chassis (ISO 7736)", ""),
    ("din_w", "178 mm", "chassis outside width (fits a standard double-DIN cage)"),
    ("din_h", "100 mm", "chassis outside height"),
    ("wall", "2.5 mm", "chassis wall"),
    ("in_w", "=din_w - 2 * wall", "inside width"),
    ("in_h", "=din_h - 2 * wall", "inside height"),
    ("ch_len", "160 mm", "flange front to rear face (depth behind the bezel)"),
    ("#", "Bezel (overhangs the DIN opening like a trim ring)", ""),
    ("bez_w", "196 mm", "bezel width (room for the chassis screws beside the panel)"),
    ("bez_h", "122 mm", "bezel height (the UC-595 ears span 114 mm)"),
    ("bez_d", "12 mm", "bezel depth, front face to chassis flange"),
    ("bez_wall", "3 mm", "bezel side wall"),
    ("face_t", "3 mm", "face thickness in front of the panel glass"),
    ("fl_t", "3 mm", "chassis flange thickness"),
    ("y_back", "=bez_d + ch_len", "rear face of the chassis (Y)"),
    ("y_in0", "=bez_d + fl_t", "inside front of the chassis (Y)"),
    ("#", "Display UC-595 7in HDMI (mounted 180 deg: connectors on +X)", ""),
    ("disp_w", "165 mm", "panel width"),
    ("disp_h", "100 mm", "panel height"),
    ("disp_t", "5 mm", "panel thickness, glass to back face"),
    ("disp_clr", "0.5 mm", "locating clearance per side"),
    ("disp_dx", "-4 mm", "panel centre X; negative leaves room for right-angle adapters on the +X connectors"),
    ("disp_dz", "0 mm", "panel centre Z"),
    ("win_w", "155 mm", "visible area width"),
    ("win_h", "87 mm", "visible area height"),
    ("win_l", "7 mm", "panel left edge to visible area"),
    ("win_b", "4 mm", "panel bottom edge to visible area"),
    ("loc_t", "1.6 mm", "locating rib thickness round the panel"),
    ("loc_h", "3 mm", "locating rib height behind the face"),
    ("ear_px", "159.05 mm", "ear hole pitch X (vendor STEP)"),
    ("ear_pz", "108.05 mm", "ear hole pitch Z"),
    ("ear_dz", "-0.15 mm", "ear pattern centre offset from panel centre, Z"),
    ("ear_boss_d", "6 mm", "ear boss diameter"),
    ("ear_pilot", "1.8 mm", "ST2.2 self-tap pilot (the ear holes measure 2.88, so the screw passes through them)"),
    ("ear_skin", "1.2 mm", "face material left in front of the ear pilots"),
    ("#", "Bezel to chassis screws (ST2.9 self-tappers through the flange into the bezel bosses)", ""),
    ("bs_x", "92.5 mm", "side screw X (+/-)"),
    ("bs_z", "45 mm", "side screw Z (+/-)"),
    ("bs_zt", "55.5 mm", "top/bottom centre screw Z (+/-)"),
    ("bs_boss_d", "7.5 mm", "screw boss diameter"),
    ("bs_pilot", "2.5 mm", "ST2.9 self-tap pilot in the boss"),
    ("bs_pilot_l", "8 mm", "pilot depth (leaves 4 mm in front of it, face included)"),
    ("bs_clear", "3.4 mm", "M3 clearance in the flange"),
    ("#", "Trays", ""),
    ("tray_t", "3 mm", "tray thickness"),
    ("tray_clr", "0.4 mm", "tray side clearance per side"),
    ("tray_y0", "=y_in0 + 2 mm", "tray front edge (clear of the panel's rear parts)"),
    ("lt_z0", "=-in_h / 2 + 3 mm", "lower tray underside (3 mm under it for screw heads)"),
    ("ut_z0", "0 mm", "upper tray underside"),
    ("ledge_w", "4 mm", "channel strip width from the side wall"),
    ("ledge_h", "4 mm", "upper tray support strip height"),
    ("ret_h", "3 mm", "retaining strip height above a tray"),
    ("strip_y0", "25 mm", "channel strips start here (front zone left free for panel cables)"),
    ("slot_w", "3.4 mm", "tray slot width (M3)"),
    ("slot_in", "8 mm", "slot inner end from the centre line"),
    ("slot_out", "6 mm", "slot outer end to tray edge"),
    ("row_p", "10 mm", "slot row pitch along Y"),
    ("row_m", "4 mm", "tray front edge to first row centre"),
    ("#", "Rear plate", ""),
    ("rp_t", "3 mm", "rear plate thickness"),
    ("rp_clr", "0.3 mm", "rear plate fit clearance per side"),
    ("post", "10 mm", "corner post size"),
    ("post_len", "15 mm", "corner post length"),
    ("post_hole", "2.5 mm", "M3 self-tap pilot in post"),
    ("post_pilot_l", "12 mm", "pilot depth"),
    ("rp_screw", "3.4 mm", "M3 clearance in plate"),
    ("shelf_l", "45 mm", "Deutsch shelf depth (housings are 41-44.5 mm)"),
    ("shelf_w", "104 mm", "Deutsch shelf width"),
    ("shelf_top", "=lt_z0", "shelf top face Z (housings stand on it)"),
    ("shelf_y0", "=y_back - shelf_l", "shelf front edge Y"),
    ("h_gap", "6 mm", "gap between housings (fingers on the latches)"),
    ("dtp4_w", "30.72 mm", "DTP 4-pos housing width (workbench BREP)"),
    ("dtp4_h", "28.51 mm", "DTP 4-pos housing height"),
    ("dtm8_w", "35.42 mm", "DTM 8-pos housing width"),
    ("dtm8_h", "22.11 mm", "DTM 8-pos housing height"),
    ("dtm6_w", "23.0 mm", "DTM 6-pos housing width"),
    ("dtm6_h", "25.69 mm", "DTM 6-pos housing height"),
    ("dtm8_x", "=(dtm6_w - dtp4_w) / 2", "speakers DTM04-08PA centre X (4 speakers, +/-); centres the three housings on the shelf"),
    ("dtp4_x", "=dtm8_x + dtm8_w / 2 + h_gap + dtp4_w / 2", "power DTP04-4P centre X (BATT, GND, ACC, spare; 25 A per pin)"),
    ("dtm6_x", "=dtm8_x - dtm8_w / 2 - h_gap - dtm6_w / 2", "CAN DTM04-6P centre X (H, L, GND per bus)"),
    ("io_z", "26 mm", "row of panel-mount I/O, centre Z (the USB-A mounts' inner nuts clear the lid)"),
    ("usba_d", "26.5 mm", "dual USB-A flush mount hole: 26 mm thread (calipered) + 0.5 mm clearance"),
    ("usba1_x", "-59 mm", "dual USB-A mount for the two dials, X (its nut, turned any way, clears the rear-plate post by 3 mm)"),
    ("usba2_x", "-19 mm", "dual USB-A mount for general USB (cameras, drives), X (40 mm pitch: 3 mm between the nuts, corners facing)"),
    ("jack_d", "6.2 mm", "3.5 mm panel jack (M6 thread) - mic in to the USB sound card"),
    ("jack_x", "9 mm", "mic jack X"),
    ("sma_d", "6.5 mm", "SMA bulkhead hole (1/4-36)"),
    ("sma_x0", "24 mm", "first SMA X"),
    ("sma_p", "22 mm", "SMA pitch (GNSS, Wi-Fi/BT, FM/SDR)"),
    ("sma_n", "3", "SMA count"),
    ("rv_w", "4 mm", "rear vent slot width"),
    ("rv_h", "12 mm", "rear vent slot height"),
    ("rv_z", "-8 mm", "rear vent centre Z (between the housings and the upper tray)"),
    ("rv_p", "8 mm", "rear vent pitch"),
    ("rv_n", "19", "rear vent count"),
    ("#", "Rails (slotted standoff carriers)", ""),
    ("rail_w", "12 mm", "rail width"),
    ("rail_h", "6 mm", "rail height"),
    ("rail_n", "10", "tray rows between the rail's end bolts"),
    ("rail_end", "5 mm", "end bolt centre from rail end"),
    ("rail_l", "=rail_n * row_p + 2 * rail_end", "rail length"),
    ("rail_slot_w", "2.9 mm", "M2.5 slot"),
    ("rail_slot_m", "10 mm", "slot end from rail end"),
    ("nut_w", "5.4 mm", "nut channel width (M2.5 nut is 5.0 A/F)"),
    ("nut_d", "2.5 mm", "nut channel depth from the underside"),
    ("rail_bolt", "3.4 mm", "M3 end bolt clearance"),
    ("rail_cb_d", "6.2 mm", "end bolt counterbore (M3 socket head)"),
    ("rail_cb_h", "3.2 mm", "counterbore depth"),
    ("#", "Side bracket holes (ST4.8 self-tappers into internal pads)", ""),
    ("mnt_d", "4.0 mm", "ST4.8 self-tap pilot through the wall and pad"),
    ("mnt_y0", "40 mm", "first column Y"),
    ("mnt_yp", "20 mm", "column pitch"),
    ("mnt_cols", "6", "columns (read when the chassis is built; rebuild to change)"),
    ("mnt_z", "35 mm", "row Z (+/-)"),
    ("mnt_pad", "12 mm", "pad size"),
    ("mnt_pad_t", "5 mm", "pad thickness inside the wall"),
    ("#", "Chassis vents", ""),
    ("cv_w", "4 mm", "vent slot width (X)"),
    ("cv_l", "50 mm", "vent slot length (Y)"),
    ("cv_p", "10 mm", "vent pitch"),
    ("cv_n", "13", "vent count"),
    ("cvt_y", "100 mm", "top vents centre Y"),
    ("cvb_y", "71 mm", "bottom vents centre Y (under the amplifier)"),
    ("#", "Reference placement (fit check only)", ""),
    ("amp_yr", "114 mm", "amplifier speaker-terminal edge Y (board turned 90 deg)"),
    ("amp_xc", "0 mm", "amplifier centre X"),
    ("amp_so", "6 mm", "amplifier standoff height"),
    ("pi_x0", "-80 mm", "SBC board left edge X (Pi-form-factor boards: Dragon Q6A, Pi 5)"),
    ("pi_y0", "26 mm", "SBC board front edge Y (HDMI side)"),
    ("pi_so", "6 mm", "SBC standoff height on the rails"),
    ("rail_y0", "16 mm", "rail front end Y (end bolts land on tray rows)"),
    ("#", "Upper tray modules", ""),
    ("sbc_t", "1.2 mm", "SBC board thickness (Dragon Q6A)"),
    ("buck_x", "45 mm", "buck converter centre X"),
    ("buck_y", "61 mm", "buck converter centre Y, midway between two slot rows (zip-tied through them)"),
    ("#", "Variant rear plate: round aviation connectors (concept)", ""),
    ("av_z", "-28 mm", "connector row centre Z (X positions follow dtp4_x, dtm8_x, dtm6_x)"),
    ("av_pwr_d", "20.2 mm", "power GX20 panel hole"),
    ("av_spk_d", "16.2 mm", "speakers GX16-8 panel hole"),
    ("av_can_d", "16.2 mm", "CAN GX16-6 panel hole"),
    ("#", "Variant bezel: Elecrow 7in 800x480 DSI panel (DSI07419T), held by a rear clamp ring", ""),
    ("dsi_w", "164.9 mm", "panel outline width (Elecrow drawing)"),
    ("dsi_h", "102 mm", "panel outline height (Elecrow drawing)"),
    ("dsi_t", "9 mm", "calipered: glass front to PCB back, at the edge the clamp presses"),
    ("dsi_nut_h", "4 mm", "corner post height above the PCB back (calipered: 13 mm from the glass front)"),
    ("dsi_act_w", "153.84 mm", "active area width (Elecrow spec)"),
    ("dsi_act_h", "85.63 mm", "active area height (Elecrow spec)"),
    ("dsi_act_dx", "-1.5 mm", "ESTIMATE from the front photo: active-area centre from outline centre, front view, + right (the right border is wider)"),
    ("dsi_act_dz", "2.3 mm", "ESTIMATE from the front photo: same, + up (the bottom border is wider)"),
    ("dsi_x", "=-dsi_act_dx", "panel outline centre X: puts the active area on the DIN axis"),
    ("dsi_z", "=-dsi_act_dz", "panel outline centre Z: puts the active area on the DIN axis"),
    ("dsi_win_m", "1 mm", "window margin past the active area per side (covers the offset estimate)"),
    ("dsi_clr", "0.5 mm", "locating clearance per side"),
    ("dsi_rib_t", "1.6 mm", "locating rib thickness (rib runs face back to PCB back)"),
    ("dsi_ring", "=dsi_w / 2 + dsi_clr + dsi_rib_t", "clamp ring outer half-width"),
    ("dsi_ring_h", "=dsi_h / 2 + dsi_clr + dsi_rib_t", "clamp ring outer half-height"),
    ("dsi_clamp_t", "=dsi_nut_h + dsi_post_clr", "clamp ring thickness: the corner posts stop just inside its back face"),
    ("dsi_band", "8.5 mm", "clamp ring band over the PCB edge"),
    ("dsi_nut_px", "154.89 mm", "corner post pitch X on Elecrow's drawing; reference only, the clamp uses the measured dsi_p* positions"),
    ("dsi_nut_pz", "91.92 mm", "corner post pitch Z on Elecrow's drawing; reference only, the clamp uses the measured dsi_p* positions"),
    ("dsi_nut_d", "=dsi_nut_od + 0.5 mm", "clamp hole round each corner standoff (the standoffs locate the panel)"),
    ("dsi_fpc_w", "136 mm", "relief along the bottom edge, where the LCD and touch FPCs wrap round"),
    ("dsi_fpc_d", "1.5 mm", "clamp relief depth over the FPCs"),
    ("dsi_btn_x", "=dsi_w / 2 - 20 mm", "backlight button X from outline centre, front view (20 mm from the edge on the drawing)"),
    ("dsi_btn_w", "8 mm", "backlight button opening width, in the clamp and the bezel rib"),
    ("dsi_ear_d", "7 mm", "clamp ear and bezel boss diameter"),
    ("dsi_ear_x", "=dsi_ring + 2.4 mm", "side ears X from panel centre (+/-)"),
    ("dsi_ear_z", "32 mm", "side ears Z (+/-), clear of the chassis screw bosses at bs_z"),
    ("dsi_eart_x", "50 mm", "top ears X (+/-)"),
    ("dsi_eart_z", "=dsi_z + dsi_h / 2 + dsi_clr + 4 mm", "top ears Z"),
    ("dsi_pilot", "1.8 mm", "ST2.2 self-tap pilot in the bezel bosses"),
    ("dsi_pilot_l", "5.5 mm", "pilot depth"),
    ("dsi_screw", "2.6 mm", "ST2.2 clearance in the clamp"),
    ("dsi_cb_d", "4.6 mm", "pan-head counterbore: the head stays in front of the chassis flange"),
    ("dsi_cb_h", "1.8 mm", "counterbore depth"),
    ("dsi_nut_od", "5.5 mm", "corner standoff diameter (measured)"),
    ("dsi_btn_d", "7.5 mm", "button notch depth below the PCB top edge (a print showed at least 1 mm spare under the switch)"),
    # The four corner posts are not the rectangle the drawing shows. Measured
    # on a real panel, each post's centre from its two nearest board edges,
    # named as seen from the BACK with the backlight switch top-left.
    ("dsi_pTL_s", "4.97 mm", "measured: back-view top-left post centre from the left edge"),
    ("dsi_pTL_e", "5.04 mm", "measured: back-view top-left post centre from the top edge"),
    ("dsi_pTR_s", "4.90 mm", "measured: back-view top-right post centre from the right edge"),
    ("dsi_pTR_e", "5.47 mm", "measured: back-view top-right post centre from the top edge"),
    ("dsi_pBL_s", "5.59 mm", "measured: back-view bottom-left post centre from the left edge"),
    ("dsi_pBL_e", "4.21 mm", "measured: back-view bottom-left post centre from the bottom edge"),
    ("dsi_pBR_s", "4.09 mm", "measured: back-view bottom-right post centre from the right edge (corrected from a fit test of the clamp)"),
    ("dsi_pBR_e", "3.88 mm", "measured: back-view bottom-right post centre from the bottom edge (corrected from a fit test of the clamp)"),
    # Stack depth, calipered on a real panel after the first BezelDSI print
    # was too shallow (it assumed a 6 mm panel). The panel is 102 mm tall,
    # more than the 100 mm DIN opening, so it can never pass into the
    # chassis: the bezel holds the whole panel and clamp and grows forward.
    ("dsi_post_clr", "0.3 mm", "the corner posts stop this far inside the clamp back, clear of the chassis flange"),
    ("dsi_comp_h", "5.28 mm", "calipered: tallest component on the panel back; inside the clamp opening, it reaches into the chassis bore"),
    ("dsi_bez_d", "=face_t + dsi_t + dsi_clamp_t", "DSI bezel depth, front face to chassis flange (the clamp ends flush with its back)"),
    ("dsi_fwd", "=dsi_bez_d - bez_d", "how far the DSI bezel's face stands forward of the UC-595 bezel's (Y = -dsi_fwd)"),
    ("#", "Wire pass-throughs: closed slots along both long edges of the upper tray, front and rear", ""),
    ("wire_nd", "14 mm", "pass-through inner edge, in from the tray edge (10 mm clear slot past the wire_bar)"),
    ("wire_nl", "28 mm", "notch length along Y"),
    ("wire_y1", "=tray_y0 + 25 mm", "front notch centre Y (behind the start of the channel strips)"),
    ("wire_y2", "=rail_y0 + rail_l + wire_nl / 2", "rear notch centre Y: starts where the SBC rails end (their rear bolts keep full bearing), ends at the rear-plate posts"),
    ("#", "Variant SBC: Seeed reComputer RK3588/RK3576 bare board (TrailCurrentCommonCADFiles/SeeedReComputerRK)", ""),
    ("rc_hpx", "108.8 mm", "board hole pitch along its long side (rails sit under the two hole columns)"),
    ("rc_hpy", "62.4 mm", "board hole pitch along each rail"),
    ("rc_hy_io", "-23 mm", "I/O-side hole row, board Y (board centre origin)"),
    ("rc_so", "10 mm", "standoff boss height on TrayUpperRK: underside parts clear the platform, fan clears the lid"),
    ("rc_y", "=y_back - rp_t + rc_recess - rc_wall_gap - rc_pcb_w / 2", "board centre Y: the I/O edge sits in the rear plate's inside pocket"),
    ("rc_z", "=ut_z0 + tray_t + rc_so", "board bottom Z"),
    ("#", "Variant: reComputer RK3588 flush on the back wall (RearPlateRK3588 + platform TrayUpperRK)", ""),
    ("rc_pcb_w", "85 mm", "board width, I/O edge to header edge (measured 84.7)"),
    ("rc_pcb_t", "1.6 mm", "ESTIMATE: board thickness"),
    ("rc_wall_gap", "0.2 mm", "board I/O edge to the floor of the rear plate's inside pocket (Seeed's case leaves 0.1)"),
    ("rc_io_over", "2 mm", "measured: the connectors stand this far past the board edge, into the plate"),
    ("rc_top", "=rc_z + rc_pcb_t", "PCB top Z: the port openings are measured from here"),
    # Port openings: Seeed's own RK3588 top cover (recomputer_rk3588_top_cover_abs.stp).
    # Board turned I/O to the rear, so world X = the case's X.
    ("rc_cut_clr", "0.25 mm", "extra clearance per side on Seeed's port openings (FDM holes print small)"),
    ("rc_cut_b", "1.4 mm", "Seeed case: the port openings start this far below the PCB top (its parting line)"),
    ("rc_usb_x0", "-56.18 mm", "Seeed case: USB-A stack opening 1, X from"),
    ("rc_usb_w", "15.46 mm", "Seeed case: USB-A stack opening width"),
    ("rc_usb_p", "17.6 mm", "Seeed case: USB-A opening pitch"),
    ("rc_hdmi_x0", "-19.68 mm", "Seeed case: HDMI opening 1, X from"),
    ("rc_hdmi_w", "6.11 mm", "Seeed case: HDMI opening width (the ports stand on edge)"),
    ("rc_hdmi_p", "11.85 mm", "Seeed case: HDMI opening pitch (3 ports)"),
    ("rc_tall_h", "17.11 mm", "Seeed case: USB-A and HDMI opening top above the PCB top (USB stack calipered 16.52)"),
    ("rc_rj_x0", "12.37 mm", "Seeed case: dual RJ45 opening, X from"),
    ("rc_rj_w", "31.94 mm", "Seeed case: dual RJ45 opening width"),
    ("rc_rj_h", "13.97 mm", "Seeed case: RJ45 opening top above the PCB top"),
    ("rc_dc_x0", "46.52 mm", "Seeed case: DC jack opening, X from"),
    ("rc_dc_w", "9.96 mm", "Seeed case: DC jack opening width"),
    ("rc_dc_h", "11.56 mm", "Seeed case: DC jack opening top above the PCB top"),
    ("rc_rec_m", "2 mm", "inside pocket margin above and below the port openings"),
    ("rc_recess", "=rp_t - rc_io_over + rc_wall_gap", "inside pocket depth round the ports: the board edge sits in it, so the connector faces (rc_io_over past the edge) end flush with the plain outside face"),
    ("rc_io_x", "68 mm", "SMA columns beside the board, X (+/-)"),
    ("rc_io_z1", "28 mm", "upper row Z: an SMA each side (nuts clear the corner posts)"),
    ("rc_io_z2", "14 mm", "lower row Z: GNSS SMA on +X (clear of the platform)"),
    ("rc_boss_d", "6.5 mm", "board standoff boss diameter"),
    ("rc_boss_pilot", "2.5 mm", "ST2.9 self-tap pilot: the screw fills the 3.25 mm board hole, so the board cannot shift"),
    ("rc_boss_pilot_l", "=rc_so", "pilot depth from the boss top (the platform's 3 mm stays under it)"),
    ("rc_lip_t", "8 mm", "platform rear lip depth along Y (screwed to the rear plate)"),
    ("rc_lip_h", "6 mm", "lip height above the platform: 4 mm under the PCB, clear of the connector pins"),
    ("rc_lip_w", "20 mm", "each lip block's width along X"),
    ("rc_lip_x", "30 mm", "lip blocks and their screws, X (+/-)"),
    ("rc_lip_z", "=ut_z0 + tray_t + rc_lip_h / 2", "lip screw Z"),
    ("rc_lip_pilot", "1.8 mm", "ST2.2 self-tap pilot in the lip"),
    ("rc_lip_pilot_l", "7 mm", "pilot depth into the lip"),
    ("rc_lip_screw", "2.6 mm", "ST2.2 clearance in the rear plate"),
    ("rc_rows_y1", "=rc_y - rc_pcb_w / 2 - 3 mm", "the platform's slot rows stop here, in front of the board"),
    ("#", "RearPlateRK3588 Deutsch row: a DTM04-2P added at the +X end, under the board's DC barrel jack; all four re-centred", ""),
    ("dtm2_w", "20 mm", "DTM 2-pos housing width (workbench BREP)"),
    ("dtm2_h", "19.81 mm", "DTM 2-pos housing height"),
    ("rc_row_w", "=dtm2_w + dtm6_w + dtm8_w + dtp4_w + 3 * h_gap", "RK plate: Deutsch row width"),
    ("rc_dtm2_x", "=rc_dtp4_x + dtp4_w / 2 + h_gap + dtm2_w / 2", "RK plate: DTM04-2P centre X (+X end, under the board's DC barrel jack)"),
    ("rc_dtm6_x", "=-rc_row_w / 2 + dtm6_w / 2", "RK plate: CAN DTM04-6P centre X (-X end)"),
    ("rc_dtm8_x", "=rc_dtm6_x + dtm6_w / 2 + h_gap + dtm8_w / 2", "RK plate: speakers DTM04-08PA centre X"),
    ("rc_dtp4_x", "=rc_dtm8_x + dtm8_w / 2 + h_gap + dtp4_w / 2", "RK plate: power DTP04-4P centre X"),
    ("rc_shelf_w", "=rc_row_w + 3 mm", "RK plate: Deutsch shelf width"),
    ("#", "RK plate: FM tuner (Nooelec NESDR SMArt v5) threaded through the +X upper SMA hole", ""),
    ("fm_w", "16.9 mm", "Nooelec datasheet: tuner width (lies along X)"),
    ("fm_h", "14.2 mm", "Nooelec datasheet: tuner height (along Z)"),
    ("fm_l", "59.1 mm", "Nooelec datasheet: tuner length (ESTIMATE: taken as the body without the SMA and USB plug)"),
    ("fm_usb_l", "12 mm", "ESTIMATE: USB-A plug beyond the body"),
    ("fm_sma_l", "8 mm", "ESTIMATE: SMA thread standing out of the tuner's end cap"),
    ("fm_clr", "0.3 mm", "locating pocket clearance per side"),
    ("fm_pocket", "1.5 mm", "locating pocket in the plate's inside face: keeps the tuner square to the board and leaves more SMA thread outside"),
    ("rc_pcb_l", "115 mm", "board length along X (measured 115.1)"),
    ("rc_rec_clr", "0.5 mm", "inside port pocket clearance past each end of the board"),
    ("rc_hdmi_bev", "2.3 mm", "Seeed case: 45 deg bevel on each HDMI opening's +X (narrow) side, kept inside Seeed's own opening at every wall depth"),
    ("wire_bar", "4 mm", "upper tray wire pass-throughs: bar left along the tray edge so each is a closed slot, not an open notch; it rides in the channel strip"),
    ("wire_frame", "2.5 mm", "solid frame round each wire pass-through, so the strips between slot rows join it instead of ending loose (its edges fall in the gaps between rows)"),
    ("boss_ch", "1.5 mm", "45 deg chamfer foot round the base of every printed boss and standoff: layer lines make a plain cylinder weak where it leaves a flat face"),
]

# Every printed part is black ABS. The trays are meant to be milled from
# aluminium later, from the same geometry.
BLACK_ABS = (0.06, 0.06, 0.065)
COLOURS = {name: BLACK_ABS for name in
           ("Bezel", "Chassis", "TrayLower", "TrayUpper", "Rail", "RearPlate",
            "RearPlateAviation", "BezelDSI", "ClampDSI", "RearPlateRK3588", "TrayUpperRK")}
# built, but hidden: swap in for the alternative
VARIANTS = ("RearPlateAviation", "BezelDSI", "ClampDSI", "RearPlateRK3588", "TrayUpperRK")
VARIANT_GROUPS = ("Variant_Aviation", "Variant_DSI", "Variant_ReComputer")


# ---------------------------------------------------------------- helpers

def ev(doc, expr):
    """Evaluate a sheet expression to a float in mm (or a plain number)."""
    q = doc.getObject(SHEET).evalExpression(expr)
    return float(getattr(q, "Value", q))


def feature(body, role):
    return {f.Role: f for f in body.Origin.OriginFeatures}[role]


def new_body(doc, name):
    old = doc.getObject(name)
    if old is not None:
        old.removeObjectsFromDocument()
        doc.removeObject(name)
    return doc.addObject("PartDesign::Body", name)


def sketch(body, name, role, offset=None):
    """Sketch on an origin plane.

    XY: local (x, y) = world (X, Y); offset moves +Z.
    XZ: local (x, y) = world (X, Z); offset moves -Y, so pass "-(...)" for +Y.
        On an XZ sketch a Pad grows -Y and a Pocket cuts +Y; Reversed flips both.
    YZ: local (x, y) = world (Y, Z); offset moves +X.
    """
    sk = body.newObject("Sketcher::SketchObject", name)
    sk.AttachmentSupport = [(feature(body, role), "")]
    sk.MapMode = "FlatFace"
    if offset:
        sk.setExpression(".AttachmentOffset.Base.z", offset)
    return sk


def _named(sk, con, name, expr):
    i = sk.addConstraint(con)
    sk.renameConstraint(i, name)
    sk.setExpression("Constraints." + name, expr)


def rect_c(sk, pre, cx, cy, w, h):
    """Fully constrained rectangle centred on (cx, cy); all args are sheet expressions."""
    doc = sk.Document
    cxv, cyv, wv, hv = (ev(doc, e) for e in (cx, cy, w, h))
    x0, y0 = cxv - wv / 2, cyv - hv / 2
    pts = [(x0, y0), (x0 + wv, y0), (x0 + wv, y0 + hv), (x0, y0 + hv)]
    g0 = sk.GeometryCount
    for i in range(4):
        a, b = pts[i], pts[(i + 1) % 4]
        sk.addGeometry(Part.LineSegment(V(a[0], a[1], 0), V(b[0], b[1], 0)))
    sk.addConstraint([Sketcher.Constraint("Coincident", g0 + i, 2, g0 + (i + 1) % 4, 1) for i in range(4)]
                     + [Sketcher.Constraint("Horizontal", g0), Sketcher.Constraint("Horizontal", g0 + 2),
                        Sketcher.Constraint("Vertical", g0 + 1), Sketcher.Constraint("Vertical", g0 + 3)])
    _named(sk, Sketcher.Constraint("DistanceX", g0, 1, g0, 2, wv), pre + "_w", w)
    _named(sk, Sketcher.Constraint("DistanceY", g0 + 1, 1, g0 + 1, 2, hv), pre + "_h", h)
    _named(sk, Sketcher.Constraint("DistanceX", -1, 1, g0, 1, x0), pre + "_x", "(%s) - (%s) / 2" % (cx, w))
    _named(sk, Sketcher.Constraint("DistanceY", -1, 1, g0, 1, y0), pre + "_y", "(%s) - (%s) / 2" % (cy, h))


def poly_c(sk, pre, pts):
    """Closed polygon, every vertex fixed by a pair of sheet expressions."""
    doc = sk.Document
    vals = [(ev(doc, x), ev(doc, y)) for x, y in pts]
    n, g0 = len(pts), sk.GeometryCount
    for i in range(n):
        a, b = vals[i], vals[(i + 1) % n]
        sk.addGeometry(Part.LineSegment(V(a[0], a[1], 0), V(b[0], b[1], 0)))
    sk.addConstraint([Sketcher.Constraint("Coincident", g0 + i, 2, g0 + (i + 1) % n, 1) for i in range(n)])
    for i, ((x, y), (xv, yv)) in enumerate(zip(pts, vals)):
        _named(sk, Sketcher.Constraint("DistanceX", -1, 1, g0 + i, 1, xv), "%s_x%d" % (pre, i), x)
        _named(sk, Sketcher.Constraint("DistanceY", -1, 1, g0 + i, 1, yv), "%s_y%d" % (pre, i), y)


def circle(sk, pre, x, y, d):
    doc = sk.Document
    xv, yv, dv = (ev(doc, e) for e in (x, y, d))
    g = sk.addGeometry(Part.Circle(V(xv, yv, 0), V(0, 0, 1), dv / 2))
    _named(sk, Sketcher.Constraint("Diameter", g, dv), pre + "_d", d)
    _named(sk, Sketcher.Constraint("DistanceX", -1, 1, g, 3, xv), pre + "_x", x)
    _named(sk, Sketcher.Constraint("DistanceY", -1, 1, g, 3, yv), pre + "_y", y)


def _extrude(body, kind, name, sk, length, reversed_, side, through):
    f = body.newObject("PartDesign::" + kind, name)
    f.Profile = sk
    if through:
        f.Type = "ThroughAll"
    else:
        f.setExpression("Length", length)
    f.Reversed = reversed_
    if side:
        f.SideType = side
    body.Tip = f
    return f


def pad(body, name, sk, length, reversed_=False, side=None):
    return _extrude(body, "Pad", name, sk, length, reversed_, side, False)


def pocket(body, name, sk, length=None, reversed_=False, side=None, through=False):
    return _extrude(body, "Pocket", name, sk, length, reversed_, side, through)


def boss_foot(body, name, plane, offset, pts, d, reversed_=False):
    """45 deg chamfer foot round the base of round bosses of diameter d at pts,
    on the same sketch plane (and direction) as the boss pad. Call it straight
    after the boss pad, before its pilot pocket, so the pilot runs through the
    foot. Layer lines make a plain printed cylinder weak where it leaves a flat
    face; the foot spreads that joint."""
    sk = sketch(body, "sk_" + name, plane, offset)
    for i, (x, y) in enumerate(pts):
        circle(sk, "%s%d" % (name, i), x, y, "(%s) + 2 * Design.boss_ch" % d)
    f = pad(body, name, sk, "Design.boss_ch", reversed_=reversed_)
    f.TaperAngle = -45    # negative narrows: d + 2 * boss_ch at the base, d at the top
    return f


def pattern(body, name, feats, axis_role, occ, length, reversed_=False):
    p = body.newObject("PartDesign::LinearPattern", name)
    p.Originals = feats
    p.Direction = (feature(body, axis_role), [""])
    p.Reversed = reversed_
    p.setExpression("Occurrences", occ)
    p.setExpression("Length", length)
    body.Tip = p
    return p


def mirror(body, name, feats, plane_role):
    m = body.newObject("PartDesign::Mirrored", name)
    m.Originals = feats
    m.MirrorPlane = (feature(body, plane_role), [""])
    body.Tip = m
    return m


def report(body):
    doc = body.Document
    doc.recompute()
    c = COLOURS.get(body.Name)
    if c and App.GuiUp:
        body.ViewObject.ShapeColor = c
        body.Tip.ViewObject.ShapeColor = c
    bb = body.Shape.BoundBox
    return "%s: volume %.1f mm3, X %.2f..%.2f Y %.2f..%.2f Z %.2f..%.2f, valid %s" % (
        body.Name, body.Shape.Volume, bb.XMin, bb.XMax, bb.YMin, bb.YMax, bb.ZMin, bb.ZMax,
        body.Shape.isValid())


# ---------------------------------------------------------------- stages

def start(path=None):
    doc = App.getDocument(DOC_NAME) if DOC_NAME in App.listDocuments() else App.newDocument(DOC_NAME)
    sh = doc.getObject(SHEET) or doc.addObject("Spreadsheet::Sheet", SHEET)
    sh.set("A1", "Parameter")
    sh.set("B1", "Value")
    sh.set("C1", "Notes")
    row = 2
    for alias, value, note in PARAMS:
        if alias == "#":
            sh.set("A%d" % row, "'" + value)
            row += 1
            continue
        sh.set("A%d" % row, alias)
        # always a formula: a bare "-4 mm" would be stored as text
        sh.set("B%d" % row, value if value.startswith("=") else "=" + value)
        if sh.getAlias("B%d" % row) != alias:
            sh.setAlias("B%d" % row, alias)
        sh.set("C%d" % row, note)
        row += 1
    doc.recompute()
    if path:
        doc.saveAs(path)
    return doc


def build_bezel(doc):
    b = new_body(doc, "Bezel")
    # outer block, Y 0 .. bez_d
    sk = sketch(b, "sk_BezelOuter", "XZ_Plane")
    rect_c(sk, "bez", "0 mm", "0 mm", "Design.bez_w", "Design.bez_h")
    pad(b, "BezelBlock", sk, "Design.bez_d", reversed_=True)
    # hollow behind the face, Y face_t .. bez_d
    sk = sketch(b, "sk_BezelCavity", "XZ_Plane", "-Design.bez_d")
    rect_c(sk, "cav", "0 mm", "0 mm", "Design.bez_w - 2 * Design.bez_wall",
           "Design.bez_h - 2 * Design.bez_wall")
    pocket(b, "BezelCavity", sk, "Design.bez_d - Design.face_t", reversed_=True)
    # screen window through the face
    sk = sketch(b, "sk_Window", "XZ_Plane")
    rect_c(sk, "win",
           "Design.disp_dx - Design.disp_w / 2 + Design.win_l + Design.win_w / 2",
           "Design.disp_dz - Design.disp_h / 2 + Design.win_b + Design.win_h / 2",
           "Design.win_w", "Design.win_h")
    pocket(b, "Window", sk, through=True, side="Symmetric")
    # locating rib round the panel, on the face back
    sk = sketch(b, "sk_LocRib", "XZ_Plane", "-Design.face_t")
    rect_c(sk, "ribo", "Design.disp_dx", "Design.disp_dz",
           "Design.disp_w + 2 * Design.disp_clr + 2 * Design.loc_t",
           "Design.disp_h + 2 * Design.disp_clr + 2 * Design.loc_t")
    rect_c(sk, "ribi", "Design.disp_dx", "Design.disp_dz",
           "Design.disp_w + 2 * Design.disp_clr", "Design.disp_h + 2 * Design.disp_clr")
    pad(b, "LocRib", sk, "Design.loc_h", reversed_=True)
    # UC-595 ear bosses, face back to the ears' front face
    sk = sketch(b, "sk_EarBoss", "XZ_Plane", "-Design.face_t")
    for i, (sx, sz) in enumerate([(1, 1), (-1, 1), (1, -1), (-1, -1)]):
        circle(sk, "eb%d" % i, "Design.disp_dx %s Design.ear_px / 2" % ("+" if sx > 0 else "-"),
               "Design.disp_dz + Design.ear_dz %s Design.ear_pz / 2" % ("+" if sz > 0 else "-"),
               "Design.ear_boss_d")
    pad(b, "EarBoss", sk, "Design.disp_t", reversed_=True)
    boss_foot(b, "EarBossFoot", "XZ_Plane", "-Design.face_t",
              [("Design.disp_dx %s Design.ear_px / 2" % ("+" if sx > 0 else "-"),
                "Design.disp_dz + Design.ear_dz %s Design.ear_pz / 2" % ("+" if sz > 0 else "-"))
               for sx, sz in [(1, 1), (-1, 1), (1, -1), (-1, -1)]],
              "Design.ear_boss_d", reversed_=True)
    # the ear bosses stand beside the panel: keep their feet out of its pocket
    sk = sketch(b, "sk_PanelClear", "XZ_Plane", "-Design.face_t")
    rect_c(sk, "pcl", "Design.disp_dx", "Design.disp_dz",
           "Design.disp_w + 2 * Design.disp_clr", "Design.disp_h + 2 * Design.disp_clr")
    pocket(b, "PanelClear", sk, "Design.boss_ch")
    sk = sketch(b, "sk_EarPilot", "XZ_Plane", "-(Design.face_t + Design.disp_t)")
    for i, (sx, sz) in enumerate([(1, 1), (-1, 1), (1, -1), (-1, -1)]):
        circle(sk, "ep%d" % i, "Design.disp_dx %s Design.ear_px / 2" % ("+" if sx > 0 else "-"),
               "Design.disp_dz + Design.ear_dz %s Design.ear_pz / 2" % ("+" if sz > 0 else "-"),
               "Design.ear_pilot")
    pocket(b, "EarPilot", sk, "Design.disp_t + Design.face_t - Design.ear_skin", reversed_=True)
    # chassis screw bosses with self-tap pilots: four at the sides, two top/bottom centre
    pts = [("Design.bs_x", "Design.bs_z"), ("-Design.bs_x", "Design.bs_z"),
           ("Design.bs_x", "-Design.bs_z"), ("-Design.bs_x", "-Design.bs_z"),
           ("0 mm", "Design.bs_zt"), ("0 mm", "-Design.bs_zt")]
    sk = sketch(b, "sk_ScrewBoss", "XZ_Plane", "-Design.face_t")
    for i, (x, z) in enumerate(pts):
        circle(sk, "sb%d" % i, x, z, "Design.bs_boss_d")
    pad(b, "ScrewBoss", sk, "Design.bez_d - Design.face_t", reversed_=True)
    boss_foot(b, "ScrewBossFoot", "XZ_Plane", "-Design.face_t", pts, "Design.bs_boss_d", reversed_=True)
    sk = sketch(b, "sk_Pilot", "XZ_Plane", "-Design.bez_d")
    for i, (x, z) in enumerate(pts):
        circle(sk, "si%d" % i, x, z, "Design.bs_pilot")
    pocket(b, "Pilot", sk, "Design.bs_pilot_l", reversed_=True)
    return report(b)


# ------------------------------------------------ variant: Elecrow 7in DSI

# The glass covers the panel's four brass corner nuts, so it cannot be screwed
# from the front. A clamp ring behind the PCB presses it into the bezel; the
# nuts sit in holes in the ring and locate it. The ring ends flush with the
# bezel back, so nothing reaches the chassis flange.

def _dsi_side(sx, sz):
    """Side ear centre: X follows the panel, Z is about the DIN axis."""
    return ("Design.dsi_x %s Design.dsi_ear_x" % ("+" if sx > 0 else "-"),
            "%sDesign.dsi_ear_z" % ("" if sz > 0 else "-"))


def _dsi_posts():
    """The four corner post centres in the model's front view, from the
    measured back-view positions: the back view's left edge is the front's
    right, so back-left posts land at +X."""
    return [("Design.dsi_x + Design.dsi_w / 2 - Design.dsi_pTL_s", "Design.dsi_z + Design.dsi_h / 2 - Design.dsi_pTL_e"),
            ("Design.dsi_x - Design.dsi_w / 2 + Design.dsi_pTR_s", "Design.dsi_z + Design.dsi_h / 2 - Design.dsi_pTR_e"),
            ("Design.dsi_x + Design.dsi_w / 2 - Design.dsi_pBL_s", "Design.dsi_z - Design.dsi_h / 2 + Design.dsi_pBL_e"),
            ("Design.dsi_x - Design.dsi_w / 2 + Design.dsi_pBR_s", "Design.dsi_z - Design.dsi_h / 2 + Design.dsi_pBR_e")]


def _dsi_ears():
    pts = [_dsi_side(sx, sz) for sx, sz in [(1, 1), (-1, 1), (1, -1), (-1, -1)]]
    pts += [("Design.dsi_eart_x", "Design.dsi_eart_z"), ("-Design.dsi_eart_x", "Design.dsi_eart_z")]
    return pts


# The panel, moved down to centre the picture, sits over the bottom centre
# chassis screw, so this bezel uses the other five.
DSI_CHASSIS_SCREWS = [("Design.bs_x", "Design.bs_z"), ("-Design.bs_x", "Design.bs_z"),
                      ("Design.bs_x", "-Design.bs_z"), ("-Design.bs_x", "-Design.bs_z"),
                      ("0 mm", "Design.bs_zt")]


# The DSI bezel is deeper than the UC-595 one and grows FORWARD, so its back,
# the clamp's back and the chassis stay at Y = bez_d. Its planes, as Y values:
DSI_Y_FRONT = "(Design.bez_d - Design.dsi_bez_d)"                 # bezel front face
DSI_Y_GLASS = "(%s + Design.face_t)" % DSI_Y_FRONT                 # glass front
DSI_Y_PCB = "(%s + Design.face_t + Design.dsi_t)" % DSI_Y_FRONT    # PCB back, clamp front


def build_bezel_dsi(doc):
    b = new_body(doc, "BezelDSI")
    sk = sketch(b, "sk_BezelOuter", "XZ_Plane", "-" + DSI_Y_FRONT)
    rect_c(sk, "bez", "0 mm", "0 mm", "Design.bez_w", "Design.bez_h")
    pad(b, "BezelBlock", sk, "Design.dsi_bez_d", reversed_=True)
    sk = sketch(b, "sk_BezelCavity", "XZ_Plane", "-Design.bez_d")
    rect_c(sk, "cav", "0 mm", "0 mm", "Design.bez_w - 2 * Design.bez_wall",
           "Design.bez_h - 2 * Design.bez_wall")
    pocket(b, "BezelCavity", sk, "Design.dsi_bez_d - Design.face_t", reversed_=True)
    # window: the active area plus a margin, centred on the DIN axis
    sk = sketch(b, "sk_Window", "XZ_Plane")
    rect_c(sk, "win", "0 mm", "0 mm", "Design.dsi_act_w + 2 * Design.dsi_win_m",
           "Design.dsi_act_h + 2 * Design.dsi_win_m")
    pocket(b, "Window", sk, through=True, side="Symmetric")
    # locating rib round the panel outline, face back to PCB back
    sk = sketch(b, "sk_LocRib", "XZ_Plane", "-" + DSI_Y_GLASS)
    rect_c(sk, "ribo", "Design.dsi_x", "Design.dsi_z", "2 * Design.dsi_ring", "2 * Design.dsi_ring_h")
    rect_c(sk, "ribi", "Design.dsi_x", "Design.dsi_z", "Design.dsi_w + 2 * Design.dsi_clr",
           "Design.dsi_h + 2 * Design.dsi_clr")
    pad(b, "LocRib", sk, "Design.dsi_t", reversed_=True)
    # rib gap along the bottom, where the FPCs wrap round the edge
    sk = sketch(b, "sk_RibFpcGap", "XZ_Plane", "-" + DSI_Y_PCB)
    rect_c(sk, "rfg", "Design.dsi_x", "Design.dsi_z - Design.dsi_ring_h + Design.dsi_rib_t / 2",
           "Design.dsi_fpc_w", "Design.dsi_rib_t + 1 mm")
    pocket(b, "RibFpcGap", sk, "Design.dsi_t", reversed_=True)
    # rib gap along the top over the backlight button, which sits on the edge
    sk = sketch(b, "sk_RibButtonGap", "XZ_Plane", "-" + DSI_Y_PCB)
    rect_c(sk, "rbg", "Design.dsi_x + Design.dsi_btn_x",
           "Design.dsi_z + Design.dsi_ring_h - Design.dsi_rib_t / 2",
           "Design.dsi_btn_w", "Design.dsi_rib_t + 1 mm")
    pocket(b, "RibButtonGap", sk, "Design.dsi_t", reversed_=True)
    # clamp bosses with ST2.2 pilots
    sk = sketch(b, "sk_ClampBoss", "XZ_Plane", "-" + DSI_Y_GLASS)
    for i, (x, z) in enumerate(_dsi_ears()):
        circle(sk, "cb%d" % i, x, z, "Design.dsi_ear_d")
    pad(b, "ClampBoss", sk, "Design.dsi_t", reversed_=True)
    boss_foot(b, "ClampBossFoot", "XZ_Plane", "-" + DSI_Y_GLASS, _dsi_ears(), "Design.dsi_ear_d", reversed_=True)
    # the clamp bosses stand beside the panel: keep their feet out of its pocket
    sk = sketch(b, "sk_PanelClearDSI", "XZ_Plane", "-" + DSI_Y_GLASS)
    rect_c(sk, "pcl", "Design.dsi_x", "Design.dsi_z",
           "Design.dsi_w + 2 * Design.dsi_clr", "Design.dsi_h + 2 * Design.dsi_clr")
    pocket(b, "PanelClearDSI", sk, "Design.boss_ch")
    sk = sketch(b, "sk_ClampPilot", "XZ_Plane", "-" + DSI_Y_PCB)
    for i, (x, z) in enumerate(_dsi_ears()):
        circle(sk, "cp%d" % i, x, z, "Design.dsi_pilot")
    pocket(b, "ClampPilot", sk, "Design.dsi_pilot_l", reversed_=True)
    # chassis screw bosses with self-tap pilots
    sk = sketch(b, "sk_ScrewBoss", "XZ_Plane", "-" + DSI_Y_GLASS)
    for i, (x, z) in enumerate(DSI_CHASSIS_SCREWS):
        circle(sk, "sb%d" % i, x, z, "Design.bs_boss_d")
    pad(b, "ScrewBoss", sk, "Design.dsi_bez_d - Design.face_t", reversed_=True)
    boss_foot(b, "ScrewBossFoot", "XZ_Plane", "-" + DSI_Y_GLASS, DSI_CHASSIS_SCREWS, "Design.bs_boss_d", reversed_=True)
    sk = sketch(b, "sk_Pilot", "XZ_Plane", "-Design.bez_d")
    for i, (x, z) in enumerate(DSI_CHASSIS_SCREWS):
        circle(sk, "si%d" % i, x, z, "Design.bs_pilot")
    pocket(b, "Pilot", sk, "Design.bs_pilot_l", reversed_=True)
    return report(b)


def build_clamp_dsi(doc):
    c = new_body(doc, "ClampDSI")
    front = "-" + DSI_Y_PCB                            # the PCB back
    sk = sketch(c, "sk_Ring", "XZ_Plane", front)
    rect_c(sk, "ring", "Design.dsi_x", "Design.dsi_z", "2 * Design.dsi_ring", "2 * Design.dsi_ring_h")
    pad(c, "Ring", sk, "Design.dsi_clamp_t", reversed_=True)
    # tabs from the ring out to each ear, then the ears
    sk = sketch(c, "sk_Tabs", "XZ_Plane", front)
    for i, (sx, sz) in enumerate([(1, 1), (-1, 1), (1, -1), (-1, -1)]):
        sgn = "+" if sx > 0 else "-"
        rect_c(sk, "ts%d" % i,
               "Design.dsi_x %s (Design.dsi_ring - 1 mm + Design.dsi_ear_x) / 2" % sgn,
               _dsi_side(sx, sz)[1],
               "Design.dsi_ear_x - Design.dsi_ring + 1 mm", "Design.dsi_ear_d")
    for i, sx in enumerate((1, -1)):
        rect_c(sk, "tt%d" % i, "%sDesign.dsi_eart_x" % ("" if sx > 0 else "-"),
               "(Design.dsi_z + Design.dsi_ring_h - 1 mm + Design.dsi_eart_z) / 2",
               "Design.dsi_ear_d", "Design.dsi_eart_z - Design.dsi_z - Design.dsi_ring_h + 1 mm")
    pad(c, "Tabs", sk, "Design.dsi_clamp_t", reversed_=True)
    sk = sketch(c, "sk_Ears", "XZ_Plane", front)
    for i, (x, z) in enumerate(_dsi_ears()):
        circle(sk, "ce%d" % i, x, z, "Design.dsi_ear_d")
    pad(c, "Ears", sk, "Design.dsi_clamp_t", reversed_=True)
    # open middle: the ring keeps a band over the PCB edge
    sk = sketch(c, "sk_Opening", "XZ_Plane", front)
    rect_c(sk, "open", "Design.dsi_x", "Design.dsi_z", "Design.dsi_w - 2 * Design.dsi_band",
           "Design.dsi_h - 2 * Design.dsi_band")
    pocket(c, "Opening", sk, through=True, side="Symmetric")
    # holes the corner posts sit in, each where it was measured
    sk = sketch(c, "sk_NutHoles", "XZ_Plane", front)
    for i, (x, z) in enumerate(_dsi_posts()):
        circle(sk, "nh%d" % i, x, z, "Design.dsi_nut_d")
    pocket(c, "NutHoles", sk, through=True, side="Symmetric")
    # notch for the backlight button: from dsi_btn_d below the PCB's top edge
    # out through the ring's top edge, so nothing closes over the switch
    sk = sketch(c, "sk_ButtonNotch", "XZ_Plane", front)
    rect_c(sk, "btn", "Design.dsi_x + Design.dsi_btn_x",
           "Design.dsi_z + (Design.dsi_h / 2 - Design.dsi_btn_d + Design.dsi_ring_h + 1 mm) / 2",
           "Design.dsi_btn_w", "Design.dsi_ring_h + 1 mm - Design.dsi_h / 2 + Design.dsi_btn_d")
    pocket(c, "ButtonNotch", sk, through=True, side="Symmetric")
    # relief over the FPCs on the bottom edge
    sk = sketch(c, "sk_FpcRelief", "XZ_Plane", front)
    rect_c(sk, "fpc", "Design.dsi_x",
           "Design.dsi_z - Design.dsi_h / 2 + (Design.dsi_band - Design.dsi_clr - Design.dsi_rib_t) / 2",
           "Design.dsi_fpc_w", "Design.dsi_band + Design.dsi_clr + Design.dsi_rib_t + 2 mm")
    pocket(c, "FpcRelief", sk, "Design.dsi_fpc_d")
    # screw holes and pan-head counterbores
    sk = sketch(c, "sk_ScrewHoles", "XZ_Plane", front)
    for i, (x, z) in enumerate(_dsi_ears()):
        circle(sk, "sh%d" % i, x, z, "Design.dsi_screw")
    pocket(c, "ScrewHoles", sk, through=True, side="Symmetric")
    sk = sketch(c, "sk_Counterbore", "XZ_Plane", "-Design.bez_d")
    for i, (x, z) in enumerate(_dsi_ears()):
        circle(sk, "cc%d" % i, x, z, "Design.dsi_cb_d")
    pocket(c, "Counterbore", sk, "Design.dsi_cb_h", reversed_=True)
    return report(c)


def add_dsi_variant(doc):
    """Panel envelope, clamp screws and the bezel's M3 hardware for the DSI
    variant, in the hidden group Variant_DSI."""
    g = _group(doc, "Variant_DSI", "Variant_DSI")
    for o in list(g.Group):
        if o.Name not in ("BezelDSI", "ClampDSI"):
            _remove_tree(doc, o)
    for name in ("BezelDSI", "ClampDSI"):
        b = doc.getObject(name)
        if b is not None and b not in g.Group:
            g.addObject(b)
    e = lambda x: ev(doc, x)
    face_t, t, nut_h = e(DSI_Y_GLASS), e("Design.dsi_t"), e("Design.dsi_nut_h")   # face_t = glass Y
    w, h, x0, z0 = e("Design.dsi_w"), e("Design.dsi_h"), e("Design.dsi_x"), e("Design.dsi_z")
    # envelope: outline slab plus the corner posts (fit check only)
    shp = Part.makeBox(w, t, h, V(x0 - w / 2, face_t, z0 - h / 2))
    for x, z in _dsi_posts():
        shp = shp.fuse(Part.makeCylinder(e("Design.dsi_nut_od") / 2, nut_h, V(e(x), face_t + t, e(z)), V(0, 1, 0)))
    ref = doc.addObject("Part::Feature", "Ref_DSI7")
    ref.Label = "Ref_DSI7 (Elecrow 7in DSI envelope)"
    ref.Shape = shp.removeSplitter()
    g.addObject(ref)
    _paint(ref, (0.12, 0.25, 0.55))
    # active area, as a thin plate on the glass (shows the picture is centred)
    aw, ah = e("Design.dsi_act_w"), e("Design.dsi_act_h")
    act = doc.addObject("Part::Feature", "Ref_DSI7_Active")
    act.Shape = Part.makeBox(aw, 0.05, ah, V(x0 + e("Design.dsi_act_dx") - aw / 2, face_t - 0.05,
                                             e("Design.dsi_act_dz") + z0 - ah / 2))
    g.addObject(act)
    _paint(act, (0.85, 0.85, 0.85))
    hw = _group(doc, "Hw_DSI", "Variant_DSI")
    yb = e("Design.bez_d") - e("Design.dsi_cb_h")
    for i, (x, z) in enumerate(_dsi_ears()):
        fastener(doc, hw, "DSI_ClampScrew%d" % i, "ISO7049-C", "ST2.2",
                 (e(x), yb, e(z)), axis=(0, 1, 0), length=6.5, colour="black")
    return "Variant_DSI: envelope, active area, 6 clamp screws (chassis screws are in Hw_Bezel)"


def build_chassis_shell(doc):
    c = new_body(doc, "Chassis")
    sk = sketch(c, "sk_Sleeve", "XZ_Plane", "-Design.bez_d")
    rect_c(sk, "slv", "0 mm", "0 mm", "Design.din_w", "Design.din_h")
    pad(c, "Sleeve", sk, "Design.ch_len", reversed_=True)
    sk = sketch(c, "sk_Flange", "XZ_Plane", "-Design.bez_d")
    rect_c(sk, "fl", "0 mm", "0 mm", "Design.bez_w", "Design.bez_h")
    pad(c, "Flange", sk, "Design.fl_t", reversed_=True)
    sk = sketch(c, "sk_Bore", "XZ_Plane", "-Design.bez_d")
    rect_c(sk, "bore", "0 mm", "0 mm", "Design.in_w", "Design.in_h")
    pocket(c, "Bore", sk, through=True, side="Symmetric")
    pts = [("Design.bs_x", "Design.bs_z"), ("-Design.bs_x", "Design.bs_z"),
           ("Design.bs_x", "-Design.bs_z"), ("-Design.bs_x", "-Design.bs_z"),
           ("0 mm", "Design.bs_zt"), ("0 mm", "-Design.bs_zt")]
    sk = sketch(c, "sk_FlangeHoles", "XZ_Plane", "-Design.bez_d")
    for i, (x, z) in enumerate(pts):
        circle(sk, "fh%d" % i, x, z, "Design.bs_clear")
    pocket(c, "FlangeHoles", sk, "Design.fl_t")
    return report(c)


def build_chassis_inside(doc):
    c = doc.getObject("Chassis")
    # Tray channels, +X wall (mirrored to -X). Sketch on the XZ plane at the
    # strip start and pad rearwards. Lower tray rests on the floor strip.
    x_strip = "Design.in_w / 2 - Design.ledge_w / 2"
    sk = sketch(c, "sk_Channels", "XZ_Plane", "-Design.strip_y0")
    # lower: floor support under the tray edge, then retaining strip above it
    rect_c(sk, "lsup", x_strip, "(-Design.in_h / 2 + Design.lt_z0) / 2",
           "Design.ledge_w", "Design.lt_z0 + Design.in_h / 2")
    rect_c(sk, "lret", x_strip,
           "Design.lt_z0 + Design.tray_t + Design.tray_clr + Design.ret_h / 2",
           "Design.ledge_w", "Design.ret_h")
    # upper: support strip under the tray, retaining strip above it
    rect_c(sk, "usup", x_strip, "Design.ut_z0 - Design.ledge_h / 2",
           "Design.ledge_w", "Design.ledge_h")
    rect_c(sk, "uret", x_strip,
           "Design.ut_z0 + Design.tray_t + Design.tray_clr + Design.ret_h / 2",
           "Design.ledge_w", "Design.ret_h")
    pad(c, "Channels", sk, "Design.y_back - Design.rp_t - Design.strip_y0", reversed_=True)
    # Side bracket pads (+X, upper row), patterned along Y, mirrored to Z and X
    # Every column is drawn in one sketch (positions bound to the sheet; the
    # count is read at build time) rather than patterned.
    cols = int(round(ev(doc, "Design.mnt_cols")))
    sk = sketch(c, "sk_MntPad", "YZ_Plane", "Design.in_w / 2 - Design.mnt_pad_t")
    for k in range(cols):
        for j, zs in enumerate(("-", "")):
            rect_c(sk, "mp%d%d" % (k, j), "Design.mnt_y0 + %d * Design.mnt_yp" % k,
                   "%sDesign.mnt_z" % zs, "Design.mnt_pad", "Design.mnt_pad")
    pad(c, "MntPad", sk, "Design.mnt_pad_t + 0.01 mm")
    sk = sketch(c, "sk_MntHole", "YZ_Plane", "Design.din_w / 2")
    for k in range(cols):
        for j, zs in enumerate(("-", "")):
            circle(sk, "mh%d%d" % (k, j), "Design.mnt_y0 + %d * Design.mnt_yp" % k,
                   "%sDesign.mnt_z" % zs, "Design.mnt_d")
    pocket(c, "MntHole", sk, "Design.wall + Design.mnt_pad_t")
    # Rear-plate corner posts with M3 pilots
    sk = sketch(c, "sk_Posts", "XZ_Plane", "-(Design.y_back - Design.rp_t - Design.post_len)")
    for i, (sx, sz) in enumerate([(1, 1), (-1, 1), (1, -1), (-1, -1)]):
        rect_c(sk, "po%d" % i,
               "%sDesign.in_w / 2 %s Design.post / 2" % ("" if sx > 0 else "-", "-" if sx > 0 else "+"),
               "%sDesign.in_h / 2 %s Design.post / 2" % ("" if sz > 0 else "-", "-" if sz > 0 else "+"),
               "Design.post", "Design.post")
    pad(c, "Posts", sk, "Design.post_len", reversed_=True)
    sk = sketch(c, "sk_PostPilot", "XZ_Plane", "-(Design.y_back - Design.rp_t)")
    for i, (sx, sz) in enumerate([(1, 1), (-1, 1), (1, -1), (-1, -1)]):
        circle(sk, "pp%d" % i,
               "%sDesign.in_w / 2 %s Design.post / 2" % ("" if sx > 0 else "-", "-" if sx > 0 else "+"),
               "%sDesign.in_h / 2 %s Design.post / 2" % ("" if sz > 0 else "-", "-" if sz > 0 else "+"),
               "Design.post_hole")
    pocket(c, "PostPilot", sk, "Design.post_pilot_l", reversed_=True)
    return report(c)


def mirror_chassis_sides(doc):
    """Mirror the +X channels and the side pads/holes; split from build_chassis_inside
    so each call stays short."""
    c = doc.getObject("Chassis")
    mirror(c, "MirrorSidesX", [doc.getObject("Channels"), doc.getObject("MntPad"),
                               doc.getObject("MntHole")], "YZ_Plane")
    return report(c)


def build_chassis_vents(doc):
    c = doc.getObject("Chassis")
    x0 = "-(Design.cv_n - 1) * Design.cv_p / 2"
    sk = sketch(c, "sk_TopVent", "XY_Plane", "Design.din_h / 2")
    rect_c(sk, "tv", x0, "Design.cvt_y", "Design.cv_w", "Design.cv_l")
    tv = pocket(c, "TopVent", sk, "Design.wall")
    pattern(c, "TopVents", [tv], "X_Axis", "Design.cv_n", "(Design.cv_n - 1) * Design.cv_p")
    sk = sketch(c, "sk_BotVent", "XY_Plane", "-Design.din_h / 2")
    rect_c(sk, "bv", x0, "Design.cvb_y", "Design.cv_w", "Design.cv_l")
    bv = pocket(c, "BotVent", sk, "Design.wall", reversed_=True)
    pattern(c, "BotVents", [bv], "X_Axis", "Design.cv_n", "(Design.cv_n - 1) * Design.cv_p")
    return report(c)


def tray_dims(name):
    """(underside Z, rear edge Y) expressions for a tray."""
    if name == "TrayLower":
        return "Design.lt_z0", "Design.shelf_y0 - 0.5 mm"
    if name == "TrayUpperRK":    # reaches the rear plate: its lip screws to it
        return "Design.ut_z0", "Design.y_back - Design.rp_t"
    return "Design.ut_z0", "Design.y_back - Design.rp_t - 0.5 mm"


def build_tray(doc, name):
    t = new_body(doc, name)
    z0, y1 = tray_dims(name)
    w = "Design.in_w - 2 * Design.tray_clr"
    sk = sketch(t, "sk_%s_Plate" % name, "XY_Plane", z0)
    rect_c(sk, "tp", "0 mm", "(Design.tray_y0 + %s) / 2" % y1, w, "%s - Design.tray_y0" % y1)
    pad(t, "%s_Plate" % name, sk, "Design.tray_t")
    # the two slots of the first row (either side of the centre web), patterned along Y
    slot_len = "(%s) / 2 - Design.slot_out - Design.slot_in" % w
    sk = sketch(t, "sk_%s_Slot" % name, "XY_Plane", "%s + Design.tray_t" % z0)
    for side, sign in (("R", ""), ("L", "-")):
        rect_c(sk, "sl" + side, "%s(Design.slot_in + (%s) / 2)" % (sign, slot_len),
               "Design.tray_y0 + Design.row_m", slot_len, "Design.slot_w")
    s = pocket(t, "%s_Slot" % name, sk, "Design.tray_t")
    # TrayUpperRK keeps slot rows only in front of the reComputer
    y_rows = "Design.rc_rows_y1" if name == "TrayUpperRK" else y1
    rows = "floor((%s - Design.tray_y0 - 2 * Design.row_m) / Design.row_p) + 1" % y_rows
    pattern(t, "%s_Rows" % name, [s], "Y_Axis", rows, "(%s - 1) * Design.row_p" % rows)
    if name.startswith("TrayUpper"):
        # wire pass-throughs to the lower deck: a closed slot near each long
        # edge, front and rear, so wires drop down beside the walls. A bar
        # (wire_bar) stays along the tray edge so the tray has no loose fingers
        # and its edge rides in the channel strip along its full length.
        wn = "WireNotch" if name == "TrayUpper" else name + "_WireNotch"
        sk = sketch(t, "sk_" + wn, "XY_Plane", "%s + Design.tray_t" % z0)
        for i, (sx, y) in enumerate([(1, "Design.wire_y1"), (-1, "Design.wire_y1"),
                                     (1, "Design.wire_y2"), (-1, "Design.wire_y2")]):
            rect_c(sk, "wn%d" % i, "%s((%s) / 2 - (Design.wire_nd + Design.wire_bar) / 2)" % ("" if sx > 0 else "-", w),
                   y, "Design.wire_nd - Design.wire_bar", "Design.wire_nl")
        pocket(t, wn, sk, "Design.tray_t")
        build_wire_frame(t, name, z0, w)
    return report(t)


def build_wire_frame(t, name, z0, w):
    """Solid frame (wire_frame wide) round each wire pass-through, padded back
    after the slot rows and the pass-through pocket. The slot rows run into the
    pass-throughs, so without it the strips between them end loose in the
    opening; with it they join the frame, and those rows' slots stop short."""
    wf = "WireFrame" if name == "TrayUpper" else name + "_WireFrame"
    sk = sketch(t, "sk_" + wf, "XY_Plane", z0)
    for i, (sx, y) in enumerate([(1, "Design.wire_y1"), (-1, "Design.wire_y1"),
                                 (1, "Design.wire_y2"), (-1, "Design.wire_y2")]):
        sg = "" if sx > 0 else "-"
        # outer edge: from wire_frame inside the opening to 1 mm short of the tray edge
        rect_c(sk, "wfo%d" % i, "%s((%s) / 2 - (Design.wire_nd + Design.wire_frame + 1 mm) / 2)" % (sg, w),
               y, "Design.wire_nd + Design.wire_frame - 1 mm", "Design.wire_nl + 2 * Design.wire_frame")
        # inner edge: the pass-through itself
        rect_c(sk, "wfi%d" % i, "%s((%s) / 2 - (Design.wire_nd + Design.wire_bar) / 2)" % (sg, w),
               y, "Design.wire_nd - Design.wire_bar", "Design.wire_nl")
    pad(t, wf, sk, "Design.tray_t")


def _rk_holes():
    """The reComputer's four mounting holes in world X, Y (board turned 180 deg
    about Z, I/O edge to the rear)."""
    rows = ("Design.rc_y - Design.rc_hy_io", "Design.rc_y - Design.rc_hy_io - Design.rc_hpy")
    return [(sx + "Design.rc_hpx / 2", y) for sx in ("", "-") for y in rows]


def build_platform_rk(doc):
    """TrayUpperRK: the upper tray for the reComputer RK3588/RK3576, after
    build_tray(doc, "TrayUpperRK"). Four printed standoff bosses at the board's
    holes put its I/O edge flush against RearPlateRK3588; a lip on the rear
    edge screws to the plate, which locates the board on the port openings and
    stops a plug pushing it forward."""
    t = doc.getObject("TrayUpperRK")
    z_top = "Design.ut_z0 + Design.tray_t"
    sk = sketch(t, "sk_RKBoss", "XY_Plane", z_top)
    for i, (x, y) in enumerate(_rk_holes()):
        circle(sk, "rkb%d" % i, x, y, "Design.rc_boss_d")
    pad(t, "RKBoss", sk, "Design.rc_so")
    boss_foot(t, "RKBossFoot", "XY_Plane", z_top, _rk_holes(), "Design.rc_boss_d")
    sk = sketch(t, "sk_RKBossPilot", "XY_Plane", "Design.rc_z")
    for i, (x, y) in enumerate(_rk_holes()):
        circle(sk, "rkp%d" % i, x, y, "Design.rc_boss_pilot")
    pocket(t, "RKBossPilot", sk, "Design.rc_boss_pilot_l")
    sk = sketch(t, "sk_RKLip", "XY_Plane", z_top)
    for i, sx in enumerate(("", "-")):
        rect_c(sk, "rkl%d" % i, sx + "Design.rc_lip_x", "Design.y_back - Design.rp_t - Design.rc_lip_t / 2",
               "Design.rc_lip_w", "Design.rc_lip_t")
    pad(t, "RKLip", sk, "Design.rc_lip_h")
    sk = sketch(t, "sk_RKLipPilot", "XZ_Plane", "-(Design.y_back - Design.rp_t)")
    for i, sx in enumerate(("", "-")):
        circle(sk, "rklp%d" % i, sx + "Design.rc_lip_x", "Design.rc_lip_z", "Design.rc_lip_pilot")
    pocket(t, "RKLipPilot", sk, "Design.rc_lip_pilot_l", reversed_=True)
    return report(t)


def build_rail(doc):
    """Rail modelled in the upper-tray position at X = 0; links place copies."""
    r = new_body(doc, "Rail")
    z0 = "Design.ut_z0 + Design.tray_t"
    yc = "Design.rail_y0 + Design.rail_l / 2"
    sk = sketch(r, "sk_RailBar", "XY_Plane", z0)
    rect_c(sk, "rb", "0 mm", yc, "Design.rail_w", "Design.rail_l")
    pad(r, "RailBar", sk, "Design.rail_h")
    sk = sketch(r, "sk_RailSlot", "XY_Plane", "%s + Design.rail_h" % z0)
    rect_c(sk, "rs", "0 mm", yc, "Design.rail_slot_w", "Design.rail_l - 2 * Design.rail_slot_m")
    pocket(r, "RailSlot", sk, "Design.rail_h")
    sk = sketch(r, "sk_NutChannel", "XY_Plane", z0)
    rect_c(sk, "nc", "0 mm", yc, "Design.nut_w", "Design.rail_l - 2 * Design.rail_slot_m + Design.nut_w")
    pocket(r, "NutChannel", sk, "Design.nut_d", reversed_=True)
    ends = ["Design.rail_y0 + Design.rail_end", "Design.rail_y0 + Design.rail_l - Design.rail_end"]
    sk = sketch(r, "sk_RailBolt", "XY_Plane", "%s + Design.rail_h" % z0)
    for i, y in enumerate(ends):
        circle(sk, "rbh%d" % i, "0 mm", y, "Design.rail_bolt")
    pocket(r, "RailBolt", sk, "Design.rail_h")
    sk = sketch(r, "sk_RailCB", "XY_Plane", "%s + Design.rail_h" % z0)
    for i, y in enumerate(ends):
        circle(sk, "rcb%d" % i, "0 mm", y, "Design.rail_cb_d")
    pocket(r, "RailCB", sk, "Design.rail_cb_h")
    return report(r)


# Deutsch housings: workbench variant and feature label per connector
DEUTSCH_VAR = {"dtp4": ("DTP4P", "Power_DTP04_4P"), "dtm8": ("DTM8P", "Speakers_DTM04_08PA"),
               "dtm6": ("DTM6P", "CAN_DTM04_6P"), "dtm2": ("DTM2P", "Aux_DTM04_2P")}


def _deutsch_row(rk3588=False):
    """(key, centre X expression) of each housing on the shelf. RearPlateRK3588
    adds a DTM04-2P at the +X end, under the board's DC barrel jack, and
    re-centres the row."""
    if rk3588:
        return [(k, "Design.rc_%s_x" % k) for k in ("dtm6", "dtm8", "dtp4", "dtm2")]
    return [(k, "Design.%s_x" % k) for k in ("dtp4", "dtm8", "dtm6")]


def _rk_ports():
    """(prefix, X from, width, height above the PCB top) of each RK3588 port
    opening, from Seeed's case."""
    out = [("usb%d" % k, "Design.rc_usb_x0 + %d * Design.rc_usb_p" % k, "Design.rc_usb_w", "Design.rc_tall_h")
           for k in range(2)]
    out += [("hdmi%d" % k, "Design.rc_hdmi_x0 + %d * Design.rc_hdmi_p" % k, "Design.rc_hdmi_w", "Design.rc_tall_h")
            for k in range(3)]
    return out + [("rj", "Design.rc_rj_x0", "Design.rc_rj_w", "Design.rc_rj_h"),
                  ("dc", "Design.rc_dc_x0", "Design.rc_dc_w", "Design.rc_dc_h")]


def build_rear_plate(doc, name="RearPlate", aviation=False, rk3588=False):
    """Rear plate. aviation=True builds the variant: no Deutsch shelf, three
    round panel holes for aviation connectors on the av_* row instead.
    rk3588=True builds RearPlateRK3588: the reComputer RK3588's own ports open
    through the plate (it sits flush against it on TrayUpperRK) in place of the
    USB-A mounts or mic jack, with three SMAs beside the board."""
    p = new_body(doc, name)
    rp_w = "Design.in_w - 2 * Design.rp_clr"
    rp_h = "Design.in_h - 2 * Design.rp_clr"
    sk = sketch(p, "sk_Plate", "XZ_Plane", "-(Design.y_back - Design.rp_t)")
    rect_c(sk, "rp", "0 mm", "0 mm", rp_w, rp_h)
    pad(p, "Plate", sk, "Design.rp_t", reversed_=True)
    if aviation:
        sk = sketch(p, "sk_Aviation", "XZ_Plane", "-Design.y_back")
        for key, d in (("dtp4", "av_pwr_d"), ("dtm8", "av_spk_d"), ("dtm6", "av_can_d")):
            circle(sk, "av_" + key, "Design.%s_x" % key, "Design.av_z", "Design." + d)
        pocket(p, "Aviation", sk, "Design.rp_t", reversed_=True)
    else:
        # shelf for the Deutsch housings, running out to the plate's rear face
        sk = sketch(p, "sk_Shelf", "XY_Plane", "-Design.in_h / 2 + Design.rp_clr")
        rect_c(sk, "sh", "0 mm", "Design.y_back - Design.shelf_l / 2",
               "Design.rc_shelf_w" if rk3588 else "Design.shelf_w", "Design.shelf_l")
        pad(p, "Shelf", sk, "Design.shelf_top + Design.in_h / 2 - Design.rp_clr")
        # openings the housings pass through (their walls refill them)
        sk = sketch(p, "sk_HousingCut", "XZ_Plane", "-Design.y_back")
        for key, x in _deutsch_row(rk3588):
            rect_c(sk, "hc_" + key, x,
                   "Design.shelf_top + Design.%s_h / 2" % key, "Design.%s_w" % key, "Design.%s_h" % key)
        pocket(p, "HousingCut", sk, "Design.rp_t", reversed_=True)
    # corner screws
    sk = sketch(p, "sk_PlateScrews", "XZ_Plane", "-Design.y_back")
    for i, (sx, sz) in enumerate([(1, 1), (-1, 1), (1, -1), (-1, -1)]):
        circle(sk, "ps%d" % i,
               "%sDesign.in_w / 2 %s Design.post / 2" % ("" if sx > 0 else "-", "-" if sx > 0 else "+"),
               "%sDesign.in_h / 2 %s Design.post / 2" % ("" if sz > 0 else "-", "-" if sz > 0 else "+"),
               "Design.rp_screw")
    pocket(p, "PlateScrews", sk, "Design.rp_t", reversed_=True)
    if rk3588:
        # Each opening is Seeed's plus rc_cut_clr a side, from rc_cut_b below
        # the PCB top. The outside face stays flat: a shallow pocket in the
        # INSIDE face, the board's length wide, takes the board edge, so the
        # connector faces end flush with the outside.
        clr, top = "Design.rc_cut_clr", "Design.rc_top"
        z0 = "%s - Design.rc_cut_b" % top
        z_lo = "%s - Design.rc_rec_m" % z0
        z_hi = "%s + Design.rc_tall_h + %s + Design.rc_rec_m" % (top, clr)
        sk = sketch(p, "sk_RKRecess", "XZ_Plane", "-(Design.y_back - Design.rp_t)")
        rect_c(sk, "rkr", "0 mm", "((%s) + (%s)) / 2" % (z_lo, z_hi),
               "Design.rc_pcb_l + 2 * Design.rc_rec_clr", "(%s) - (%s)" % (z_hi, z_lo))
        pocket(p, "RKRecess", sk, "Design.rc_recess")
        sk = sketch(p, "sk_RKPorts", "XZ_Plane", "-Design.y_back")
        for pre, x0, w, h in _rk_ports():
            if pre.startswith("hdmi"):
                # standing HDMI: bevelled at both ends of its narrow (+X) side
                xl, xr = "%s - %s" % (x0, clr), "%s + %s + %s" % (x0, w, clr)
                zb, zt, b = z0, "%s + %s + %s" % (top, h, clr), "Design.rc_hdmi_bev"
                poly_c(sk, pre, [(xl, zb), ("%s - %s" % (xr, b), zb), (xr, "%s + %s" % (zb, b)),
                                 (xr, "%s - %s" % (zt, b)), ("%s - %s" % (xr, b), zt), (xl, zt)])
                continue
            rect_c(sk, pre, "%s + (%s) / 2" % (x0, w), "%s + ((%s) + %s - Design.rc_cut_b) / 2" % (top, h, clr),
                   "%s + 2 * %s" % (w, clr), "%s + %s + Design.rc_cut_b" % (h, clr))
        pocket(p, "RKPorts", sk, "Design.rp_t", reversed_=True)
        # three SMAs beside the board (no mic jack: the board's 3.5 mm jack is
        # output only and feeds the amplifier; the cabin mic is USB); the
        # platform lip's two screws
        sk = sketch(p, "sk_RKSideIO", "XZ_Plane", "-Design.y_back")
        circle(sk, "sma0", "Design.rc_io_x", "Design.rc_io_z2", "Design.sma_d")      # GNSS
        circle(sk, "sma1", "Design.rc_io_x", "Design.rc_io_z1", "Design.sma_d")      # FM tuner's own SMA
        circle(sk, "sma2", "-Design.rc_io_x", "Design.rc_io_z1", "Design.sma_d")     # Wi-Fi
        for i, sx in enumerate(("", "-")):
            circle(sk, "lip%d" % i, sx + "Design.rc_lip_x", "Design.rc_lip_z", "Design.rc_lip_screw")
        pocket(p, "RKSideIO", sk, "Design.rp_t", reversed_=True)
        # the FM tuner's end cap sits in a pocket in the inside face
        sk = sketch(p, "sk_RKFMPocket", "XZ_Plane", "-(Design.y_back - Design.rp_t)")
        rect_c(sk, "fmp", "Design.rc_io_x", "Design.rc_io_z1", "Design.fm_w + 2 * Design.fm_clr",
               "Design.fm_h + 2 * Design.fm_clr")
        pocket(p, "RKFMPocket", sk, "Design.fm_pocket")
    else:
        # panel-mount I/O: two dual USB-A mounts (dials, general USB), mic jack, SMA row
        sk = sketch(p, "sk_IO", "XZ_Plane", "-Design.y_back")
        circle(sk, "usb1", "Design.usba1_x", "Design.io_z", "Design.usba_d")
        circle(sk, "usb2", "Design.usba2_x", "Design.io_z", "Design.usba_d")
        circle(sk, "jack", "Design.jack_x", "Design.io_z", "Design.jack_d")
        pocket(p, "IO", sk, "Design.rp_t", reversed_=True)
        sk = sketch(p, "sk_SMA", "XZ_Plane", "-Design.y_back")
        circle(sk, "sma", "Design.sma_x0", "Design.io_z", "Design.sma_d")
        s = pocket(p, "SMA", sk, "Design.rp_t", reversed_=True)
        pattern(p, "SMARow", [s], "X_Axis", "Design.sma_n", "(Design.sma_n - 1) * Design.sma_p")
    # vents between the housings and the upper tray
    sk = sketch(p, "sk_RearVent", "XZ_Plane", "-Design.y_back")
    rect_c(sk, "rv", "-(Design.rv_n - 1) * Design.rv_p / 2", "Design.rv_z", "Design.rv_w", "Design.rv_h")
    v = pocket(p, "RearVent", sk, "Design.rp_t", reversed_=True)
    pattern(p, "RearVents", [v], "X_Axis", "Design.rv_n", "(Design.rv_n - 1) * Design.rv_p")
    return report(p)


def build_rear_housings(doc, plugin_dir, name="RearPlate", suffix="", rk3588=False):
    """Deutsch termination housings on the shelf, fronts flush with the plate's rear face.

    Uses the TrailCurrent FreeCAD Tools workbench's own feature class, so each
    housing is a real feature that double-clicks into the workbench's editor.
    The frame anchor X is bound to the sheet, so moving a connector is one cell.
    """
    import sys
    if plugin_dir not in sys.path:
        sys.path.append(plugin_dir)
    import deutsch_housing_command as dhc
    p = doc.getObject(name)
    out = []
    legacy = doc.getObject("Power_DT04_6P")   # earlier power housing
    if legacy is not None and name == "RearPlate":
        doc.removeObject(legacy.Name)
    for key, xe in _deutsch_row(rk3588):
        var, label = DEUTSCH_VAR[key]
        label += suffix
        old = doc.getObject(label)
        if old is not None:
            doc.removeObject(old.Name)
        h = doc.addObject("PartDesign::FeatureAdditivePython", label)
        dhc._DeutschHousingProxy(h)
        if App.GuiUp:
            dhc._DeutschHousingViewProvider(h.ViewObject)
        dhc._add_properties(h, var)
        x = ev(doc, xe)
        frame = (V(x, ev(doc, "Design.y_back"), ev(doc, "Design.shelf_top")),
                 V(-1, 0, 0), V(0, -1, 0), V(0, 0, 1))
        dhc._store(h, var, frame, True, 0.0, 0.0, 0.0, "shelf top", "rear edge")
        h.Housing_OriginalBody = p.Name
        p.addObject(h)
        h.setExpression("Housing_FrameAnchor.x", xe)
        h.setExpression("Housing_FrameAnchor.y", "Design.y_back")
        h.setExpression("Housing_FrameAnchor.z", "Design.shelf_top")
        p.Tip = h
        doc.recompute()
        out.append("%s %s volume now %.1f" % (label, var, p.Shape.Volume))
    out.append(report(p))
    return "\n".join(out)


def add_refs(doc, amp_step=None, pi5_step=None, uc595_step=None):
    """Fit-check references, positioned from the sheet. Not printed parts."""
    out = []

    def ref(name, path, colour):
        old = doc.getObject(name)
        if old is not None:
            doc.removeObject(old.Name)
        f = doc.addObject("Part::Feature", name)
        f.Shape = Part.read(path)
        if App.GuiUp:
            f.ViewObject.ShapeColor = colour
            f.ViewObject.Transparency = 30
        return f

    if amp_step:
        a = ref("Ref_Amplifier", amp_step, (0.12, 0.37, 0.66))
        # board turned -90 deg about Z: board X (86) runs to -Y, board Y (128.6) runs to +X
        a.setExpression(".Placement.Rotation.Angle", "-90 deg")
        a.setExpression(".Placement.Rotation.Axis.z", "1")
        a.setExpression(".Placement.Base.x", "Design.amp_xc - 64.3 mm")
        a.setExpression(".Placement.Base.y", "Design.amp_yr")
        a.setExpression(".Placement.Base.z", "Design.lt_z0 + Design.tray_t + Design.amp_so")
        out.append("amp")
    if pi5_step:
        p = ref("Ref_Pi5", pi5_step, (0.10, 0.45, 0.20))
        p.setExpression(".Placement.Base.x", "Design.pi_x0")
        p.setExpression(".Placement.Base.y", "Design.pi_y0")
        p.setExpression(".Placement.Base.z",
                        "Design.ut_z0 + Design.tray_t + Design.rail_h + Design.pi_so")
        out.append("pi5")
    if uc595_step:
        d = ref("Ref_UC595", uc595_step, (0.08, 0.08, 0.10))
        d.setExpression(".Placement.Base.x", "Design.disp_dx")
        d.setExpression(".Placement.Base.z", "Design.disp_dz")
        out.append("uc595")
    # rails under the Pi's two hole columns (Pi holes 3.5 mm in from its left edge, 58 mm pitch)
    for i, x in enumerate(("Design.pi_x0 + 3.5 mm", "Design.pi_x0 + 61.5 mm")):
        name = "RailLink%d" % (i + 1)
        old = doc.getObject(name)
        if old is not None:
            doc.removeObject(old.Name)
        l = doc.addObject("App::Link", name)
        l.LinkedObject = doc.getObject("Rail")
        l.setExpression(".Placement.Base.x", x)
        out.append(name)
    doc.recompute()
    return ", ".join(out)


# ---------------------------------------------------------------- hardware
#
# Purchased parts, for fit checks and renders. Not printed. Fasteners are
# Fasteners-workbench objects (editable in its dialog); everything else is a
# Part::Feature. Positions are read from the sheet when the stage runs, so
# re-run the stage after moving a board or connector.
#
# Board mounting, as built: brass female-female standoffs. A screw comes up
# through the tray slot (or, on a Rail, up from the rail's underside channel)
# into the standoff, and the board's screw goes down into its top.

HW_COLOURS = {
    "brass": (0.80, 0.62, 0.28),
    "black": (0.10, 0.10, 0.11),
    "zinc": (0.72, 0.73, 0.75),
    "deutsch": (0.42, 0.42, 0.41),       # grey housing
    "wedgelock": (0.93, 0.40, 0.08),     # orange wedgelock
    "cable": (0.06, 0.06, 0.07),
    "red": (0.72, 0.05, 0.04), "black_w": (0.05, 0.05, 0.05), "orange_w": (0.90, 0.40, 0.05),
    "white_w": (0.88, 0.88, 0.86), "grey_w": (0.45, 0.45, 0.46), "green_w": (0.10, 0.55, 0.20),
    "dkgreen_w": (0.05, 0.30, 0.10), "purple_w": (0.45, 0.15, 0.60), "dkpurple_w": (0.25, 0.08, 0.35),
    "ltgrey_w": (0.70, 0.70, 0.72), "yellow_w": (0.95, 0.80, 0.10),
    "nickel": (0.80, 0.80, 0.78),
    "ptfe": (0.93, 0.93, 0.90),
}

# Deutsch parts: receptacle STEP, plug STEP, housing variant, mated insertion
# depth of the plug (STEP frame, found by interference scan), and the
# receptacle's offset from the workbench's DTxxP.FCStd body frame to the
# canonical housing BREP frame.
DEUTSCH = {
    "dtp4": ("DTP 4/c-dtp04-4p-99-3d.stp", "DTP 4/c-dtp06-4s-99-3d.stp", "DTP4P",
             -21.0, (0.0, -25.035, 12.67), "Power"),
    "dtm8": ("DTM 8/c-dtm04-08pa-99-3d.stp", "DTM 8/c-dtm06-08sa-99-3d.stp", "DTM8P",
             -16.5, (0.0, -19.815, 11.19), "Speakers"),
    "dtm6": ("DTM 6/c-dtm04-6p-99-3d.stp", "DTM 6/c-dtm06-6s-99-3d.stp", "DTM6P",
             -16.5, (0.0, -19.815, 11.70), "CAN"),
    # DTM2P.FCStd places the receptacle turned 180 deg about its mating axis
    # and its housing frame differs from the DTM6/8 ones (see DEUTSCH_MATE).
    "dtm2": ("DTM 2/c-dtm04-2p-99-3d.stp", "DTM 2/c-dtm06-2s-99-3d.stp", "DTM2P",
             -17.7, (0.0, -20.212, 8.793), "Aux"),
}
# (receptacle spin about its STEP Z in deg, axis the plug is flipped about to
# face it). The DTM2 plug's sockets sit at +0.9 Y and the receptacle's pins at
# -0.9 Y, so it flips about X; seated at -17.7, where only the pins overlap.
DEUTSCH_MATE = {"dtm2": (180.0, "X")}


# Wire cavities on each plug's rear face (plug STEP frame), the rear face Z,
# wire OD, and a colour per cavity. DTP takes 12 AWG, DTM 20 AWG.
HARNESS = {
    "dtp4": ([(-5.1, -3.4), (5.1, -3.4), (5.1, 3.4), (-5.1, 3.4)], -34.65, 3.2,
             ("red", "black_w", "orange_w", "white_w")),                      # BATT, GND, ACC, spare
    "dtm8": ([(x, y) for y in (-3.6, 3.6) for x in (-6.3, -2.1, 2.1, 6.3)], -30.1, 1.6,
             ("white_w", "ltgrey_w", "grey_w", "black_w", "green_w", "dkgreen_w",
              "purple_w", "dkpurple_w")),                                      # four speakers, + and -
    "dtm6": ([(x, y) for x in (-3.6, 3.6) for y in (-4.2, 0.0, 4.2)], -30.1, 1.6,
             ("yellow_w", "green_w", "black_w", "yellow_w", "green_w", "black_w")),  # CAN H, L, GND x 2
    "dtm2": ([(-2.1, 0.9), (2.1, 0.9)], -27.6, 1.6, ("white_w", "black_w")),
}


def _wire(pts, d):
    """Round wire swept along a smooth curve through *pts*."""
    sp = Part.BSplineCurve()
    sp.interpolate([V(*p) for p in pts])
    path = Part.Wire(sp.toShape())
    t = sp.tangent(sp.FirstParameter)[0]
    circ = Part.Wire(Part.makeCircle(d / 2, V(*pts[0]), t))
    return path.makePipeShell([circ], True, True)


def _harness(key, M):
    """Wires out of each cavity, gathered into a boot; returns (wires, boot, bundle point, sleeve d)."""
    cav, zr, od, cols = HARNESS[key]
    cx = sum(p[0] for p in cav) / len(cav)
    cy = sum(p[1] for p in cav) / len(cav)
    span = max(max(abs(p[0] - cx), abs(p[1] - cy)) for p in cav)
    pack = (od * 1.15 * math.sqrt(len(cav)) / 2) / max(span, 1e-6)
    wires = []
    for (x, y), c in zip(cav, cols):
        bx, by = cx + (x - cx) * pack, cy + (y - cy) * pack
        pts = [(x, y, zr + 1.0), (x, y, zr - 5.0), ((x + bx) / 2, (y + by) / 2, zr - 14.0),
               (bx, by, zr - 22.0), (bx, by, zr - 30.0)]
        w = _wire(pts, od)
        w.transformShape(M)
        wires.append((w, c))
    sleeve_d = od * 1.15 * math.sqrt(len(cav)) + 1.2
    boot = Part.makeCylinder(sleeve_d / 2 + 0.6, 10.0, V(cx, cy, zr - 34.0), V(0, 0, 1))
    boot = boot.fuse(Part.makeCone(sleeve_d / 2 + 0.6, sleeve_d / 2 - 0.2, 4.0, V(cx, cy, zr - 24.0), V(0, 0, 1)))
    boot.transformShape(M)
    end = M.multiply(V(cx, cy, zr - 34.0))
    return wires, boot.removeSplitter(), end, sleeve_d


def _group(doc, name, parent="Hardware"):
    g = doc.getObject(name)
    if g is None:
        g = doc.addObject("App::DocumentObjectGroup", name)
    if name != parent:
        top = _group(doc, parent, parent)
        if g not in top.Group:
            top.addObject(g)
    return g


def _remove_tree(doc, o):
    """Remove an object and, if it is a group, everything in it: removing a
    group alone leaves its children behind as orphans."""
    if o.TypeId in ("App::DocumentObjectGroup", "App::Part"):
        for c in list(o.Group):
            _remove_tree(doc, c)
    if doc.getObject(o.Name) is not None:
        doc.removeObject(o.Name)


def _clear_group(doc, name):
    g = doc.getObject(name)
    if g is not None:
        for o in list(g.Group):
            _remove_tree(doc, o)
    return _group(doc, name)


def _paint(o, colour):
    if App.GuiUp:
        o.ViewObject.ShapeColor = HW_COLOURS.get(colour, colour)


def _rot(axis):
    """Rotation taking a part's local +Z (head / top side) onto *axis*."""
    return App.Rotation(V(0, 0, 1), V(*axis))


def fastener(doc, group, name, ftype, dia, base, axis=(0, 0, 1),
             length=None, width=None, colour="zinc"):
    """One Fasteners-workbench part. Local +Z is the head / top side.

    Screws: head underside at z = 0, shank along -Z.
    Spacers and nuts: z = 0 .. height.  Heat-set inserts: z = -length .. 0.
    """
    import FastenersCmd
    f = doc.addObject("Part::FeaturePython", name)
    FastenersCmd.FSScrewObject(f, ftype, None)
    if App.GuiUp:
        FastenersCmd.FSViewProviderTree(f.ViewObject)
    doc.recompute([f])      # the size enumerations only refresh after a first build
    f.Diameter = dia
    doc.recompute([f])
    if width is not None:
        f.Width = width
        doc.recompute([f])
    if length is not None:
        if str(length) in f.getEnumerationsOfProperty("Length"):
            f.Length = str(length)
        else:
            f.Length = "Custom"
            f.LengthCustom = float(length)
    f.Placement = App.Placement(V(*base), _rot(axis))
    f.Label = name
    group.addObject(f)
    _paint(f, colour)
    return f


def add_board_hardware(doc, parts=("amp", "rails", "pi")):
    """Standoffs and screws for the amplifier (lower tray) and the SBC (rails)."""
    out = []
    if "amp" in parts:
        out.append(_amp_hardware(doc))
    if "rails" in parts:
        out.append(_rail_hardware(doc))
    if "pi" in parts:
        out.append(_pi_hardware(doc))
    return ", ".join(out)


def _amp_hardware(doc):
    g = _clear_group(doc, "Hw_Amplifier")
    ax, ay = ev(doc, "Design.amp_xc"), ev(doc, "Design.amp_yr")
    z_tray = ev(doc, "Design.lt_z0 + Design.tray_t")
    z_board = z_tray + ev(doc, "Design.amp_so")
    for i, (x, y) in enumerate([(ax - 61.3, ay - 3), (ax + 61.3, ay - 3),
                                (ax - 61.3, ay - 83), (ax + 61.3, ay - 83)]):
        fastener(doc, g, "Amp_Standoff%d" % i, "PCBSpacer", "M3", (x, y, z_tray),
                 width="5.5", length=6, colour="brass")
        fastener(doc, g, "Amp_ScrewUnder%d" % i, "ISO7380-1", "M3",
                 (x, y, ev(doc, "Design.lt_z0")), axis=(0, 0, -1), length=6, colour="black")
        fastener(doc, g, "Amp_ScrewTop%d" % i, "ISO7380-1", "M3",
                 (x, y, z_board + 1.6), length=4, colour="black")
    return "amp %d" % len(g.Group)


def _rail_tops(doc):
    z_rail = ev(doc, "Design.ut_z0 + Design.tray_t")
    return z_rail, z_rail + ev(doc, "Design.rail_h")


def _rail_hardware(doc):
    g = _clear_group(doc, "Hw_Rails")
    z_ut = ev(doc, "Design.ut_z0")
    z_rail, rail_top = _rail_tops(doc)
    ends = (ev(doc, "Design.rail_y0 + Design.rail_end"),
            ev(doc, "Design.rail_y0 + Design.rail_l - Design.rail_end"))
    rail_x = []
    for k in (1, 2):
        link = doc.getObject("RailLink%d" % k)
        if link is not None:
            rail_x.append(link.Placement.Base.x)
    for i, x in enumerate(rail_x):
        for j, y in enumerate(ends):
            fastener(doc, g, "Rail%d_Bolt%d" % (i + 1, j), "ISO4762", "M3",
                     (x, y, rail_top - ev(doc, "Design.rail_cb_h")), length=10, colour="black")
            fastener(doc, g, "Rail%d_Nut%d" % (i + 1, j), "ISO4032", "M3",
                     (x, y, z_ut - 2.4), colour="zinc")
    return "rails %d" % len(g.Group)


def _pi_hardware(doc):
    old = doc.getObject("Hw_Pi5")              # earlier name of this group
    if old is not None:
        for o in list(old.Group):
            doc.removeObject(o.Name)
        doc.removeObject(old.Name)
    g = _clear_group(doc, "Hw_SBC")
    z_rail, rail_top = _rail_tops(doc)
    px, py = ev(doc, "Design.pi_x0"), ev(doc, "Design.pi_y0")
    z_pi = rail_top + ev(doc, "Design.pi_so")
    z_channel = z_rail + ev(doc, "Design.nut_d")
    for i, (x, y) in enumerate([(px + 3.5, py + 3.5), (px + 61.5, py + 3.5),
                                (px + 3.5, py + 52.5), (px + 61.5, py + 52.5)]):
        fastener(doc, g, "SBC_Standoff%d" % i, "PCBSpacer", "M2.5", (x, y, rail_top),
                 width="5", length=6, colour="brass")
        fastener(doc, g, "SBC_ScrewUnder%d" % i, "ISO7045", "M2.5", (x, y, z_channel),
                 axis=(0, 0, -1), length=6, colour="zinc")
        fastener(doc, g, "SBC_ScrewTop%d" % i, "ISO7045", "M2.5",
                 (x, y, z_pi + ev(doc, "Design.sbc_t")),
                 length=4, colour="zinc")
    return "sbc %d" % len(g.Group)


def add_panel_hardware(doc):
    """Bezel screws, panel-ear screws, rear-plate screws."""
    _bezel_hardware(doc)
    g = _clear_group(doc, "Hw_Screen")
    dx, dz = ev(doc, "Design.disp_dx"), ev(doc, "Design.disp_dz + Design.ear_dz")
    epx, epz = ev(doc, "Design.ear_px") / 2, ev(doc, "Design.ear_pz") / 2
    ear_back = ev(doc, "Design.face_t + Design.disp_t") + 1.67   # ear plate, measured on the vendor STEP
    for i, (sx, sz) in enumerate([(1, 1), (-1, 1), (1, -1), (-1, -1)]):
        fastener(doc, g, "Ear_Screw%d" % i, "ISO7049-C", "ST2.2",
                 (dx + sx * epx, ear_back, dz + sz * epz), axis=(0, 1, 0), length=6.5)
    g = _clear_group(doc, "Hw_RearPlate")
    px = ev(doc, "Design.in_w / 2 - Design.post / 2")
    pz = ev(doc, "Design.in_h / 2 - Design.post / 2")
    yb = ev(doc, "Design.y_back")
    for i, (sx, sz) in enumerate([(1, 1), (-1, 1), (1, -1), (-1, -1)]):
        fastener(doc, g, "RearPlate_Screw%d" % i, "ISO7049-C", "ST2.9",
                 (sx * px, yb, sz * pz), axis=(0, 1, 0), length=13, colour="black")
    return "bezel 6, ears 4, rear plate 4"


def _bezel_hardware(doc):
    """ST2.9 x 9.5 pan-head self-tappers through the chassis flange into the
    bezel bosses (no inserts)."""
    g = _clear_group(doc, "Hw_Bezel")
    bx, bz, bzt = ev(doc, "Design.bs_x"), ev(doc, "Design.bs_z"), ev(doc, "Design.bs_zt")
    y = ev(doc, "Design.bez_d + Design.fl_t")
    pts = [(bx, bz), (-bx, bz), (bx, -bz), (-bx, -bz), (0, bzt), (0, -bzt)]
    for i, (x, z) in enumerate(pts):
        fastener(doc, g, "Bezel_Screw%d" % i, "ISO7049-C", "ST2.9", (x, y, z),
                 axis=(0, 1, 0), length=9.5, colour="black")
    return "bezel 6"


def _feature(doc, group, name, shape, colour):
    f = doc.addObject("Part::Feature", name)
    f.Shape = shape
    group.addObject(f)
    _paint(f, colour)
    return f


def _hex(af, h, base, axis):
    """Hex prism, across-flats *af*, height *h* along *axis* from *base*."""
    r = af / math.sqrt(3)
    pts = [V(r * math.cos(math.radians(30 + 60 * k)), r * math.sin(math.radians(30 + 60 * k)), 0)
           for k in range(7)]
    s = Part.Face(Part.makePolygon(pts)).extrude(V(0, 0, h))
    s.Placement = App.Placement(V(*base), _rot(axis))
    return s


def _cyl(d, h, base, axis):
    return Part.makeCylinder(d / 2, h, V(*base), V(*axis))


def _cable(start, d, runs, bend_r=12.0):
    """Round cable swept along a polyline with filleted corners."""
    pts = [V(*start)]
    for v in runs:
        pts.append(pts[-1] + V(*v))
    edges = []
    p0 = pts[0]
    for i in range(1, len(pts) - 1):
        a, b, c = pts[i - 1], pts[i], pts[i + 1]
        u1 = (b - a).normalize()
        u2 = (c - b).normalize()
        t1 = b - u1 * bend_r
        t2 = b + u2 * bend_r
        edges.append(Part.LineSegment(p0, t1).toShape())
        mid = b + ((u2 - u1).normalize()) * (bend_r * (math.sqrt(2) - 1))
        edges.append(Part.Arc(t1, mid, t2).toShape())
        p0 = t2
    edges.append(Part.LineSegment(p0, pts[-1]).toShape())
    path = Part.Wire(edges)
    circ = Part.Wire(Part.makeCircle(d / 2, pts[0], (pts[1] - pts[0]).normalize()))
    return path.makePipeShell([circ], True, True)


def add_rear_io(doc):
    """Dual USB-A mounts, SMA and 3.5 mm jack bulkheads, plus stub antennas on SMA 2 and 3."""
    g = _clear_group(doc, "Hw_RearIO")
    ga = _clear_group(doc, "Hw_Antennas")
    yb = ev(doc, "Design.y_back")
    yi = yb - ev(doc, "Design.rp_t")
    z = ev(doc, "Design.io_z")
    out, back = (0, 1, 0), (0, -1, 0)
    # Dual USB-A 3.0 flush mount: 1-1/4 in (31.75 mm) flange with both ports
    # outside, threaded body and ring nut inside, two cables out of the tail.
    # Calipered: 26 mm thread (usba_d - 0.5), 42 mm from the flange ridge to
    # the tail end, hex nut 32 mm across flats (36.95 across corners). The
    # flange, nut thickness and tail sizes are still estimates.
    fl_d, fl_t, overall = 31.75, 3.0, 3.0 + 42.0
    nut_af, nut_t, tail_d = 32.0, 4.0, 24.0
    for i, key in enumerate(("usba1_x", "usba2_x")):
        x = ev(doc, "Design." + key)
        d = ev(doc, "Design.usba_d") - 0.5
        body_l = overall - fl_t
        s = _cyl(fl_d, fl_t, (x, yb, z), out)
        for dz in (-4.6, 4.6):   # the two USB-A mouths, stacked one above the other
            s = s.cut(Part.makeBox(13.0, 8.0, 5.8, V(x - 6.5, yb - 5.0, z + dz - 2.9)))
        s = s.fuse(_cyl(d, 22.0, (x, yb - 22.0, z), out))
        s = s.fuse(_hex(nut_af, nut_t, (x, yi - nut_t, z), out))
        s = s.fuse(_cyl(tail_d, body_l - 22.0, (x, yb - body_l, z), out))
        _feature(doc, g, "USBA_Mount%d" % (i + 1), s.removeSplitter(), "black")
        for j, dz in enumerate((4.0, -4.0)):
            _feature(doc, g, "USBA_Cable%d%s" % (i + 1, "ab"[j]),
                     _cable((x, yb - body_l, z + dz), 5.0, [(0, -16, 0), (0, 0, -18 - dz)], 8.0), "cable")
    x0, p, n = ev(doc, "Design.sma_x0"), ev(doc, "Design.sma_p"), int(ev(doc, "Design.sma_n"))
    for i in range(n):
        # SMA 1 is GNSS: the active antenna is remote, on a cable
        _sma(doc, g, ga if i else None, "", i + 1, x0 + i * p, z)
    _mic_jack(doc, g, "", ev(doc, "Design.jack_x"), z)
    return "rear io %d, antennas %d" % (len(g.Group), len(ga.Group))


def _sma(doc, g, ga, pre, n, x, z, runs=((0, -18, 0), (0, 0, -14)), bend_r=8.0):
    """SMA bulkhead (threaded body and nut outside, hex body inside, RG178
    pigtail), with a stub antenna in *ga* unless that is None."""
    out = (0, 1, 0)
    yb = ev(doc, "Design.y_back")
    yi = yb - ev(doc, "Design.rp_t")
    s = _cyl(6.35, 9.5, (x, yb, z), out)
    s = s.fuse(_hex(8.0, 2.0, (x, yb, z), out))
    s = s.fuse(_hex(8.0, 4.0, (x, yi - 4.0, z), out))
    s = s.fuse(_cyl(4.0, 6.0, (x, yi - 10.0, z), out))
    s = s.cut(_cyl(4.6, 4.0, (x, yb + 5.6, z), out))
    _feature(doc, g, "%sSMA_Bulkhead%d" % (pre, n), s.removeSplitter(), "brass")
    _feature(doc, g, "%sSMA_Pin%d" % (pre, n),
             _cyl(4.4, 3.5, (x, yb + 5.6, z), out).fuse(_cyl(1.0, 4.0, (x, yb + 8.0, z), out)),
             "ptfe")
    _feature(doc, g, "%sSMA_Pigtail%d" % (pre, n),
             _cable((x, yi - 10.0, z), 2.6, list(runs), bend_r=bend_r), "cable")
    if ga is None:
        return
    a = _cyl(9.0, 12.0, (x, yb + 9.5, z), out)
    a = a.fuse(Part.makeSphere(5.0, V(x, yb + 24.0, z)))
    a = a.fuse(_cyl(10.0, 90.0, (x, yb + 24.0, z), (0, 0, 1)))
    a = a.fuse(Part.makeSphere(5.0, V(x, yb + 24.0, z + 90.0)))
    _feature(doc, ga, "%sAntenna_SMA%d" % (pre, n), a.removeSplitter(), "black")


def _mic_jack(doc, g, pre, x, z, runs=((0, -14, 0), (0, 0, -16)), bend_r=8.0):
    """3.5 mm mic jack: a TRS panel-mount extension (M6 x 6.9 mm thread, 8 mm
    knurled nut, moulded body 12.4 mm across and 34.5 mm long behind the
    plate). Its plug goes into the mic socket of the sound card or headset
    splitter."""
    out = (0, 1, 0)
    yb = ev(doc, "Design.y_back")
    yi = yb - ev(doc, "Design.rp_t")
    thread, body_d, body_l = 6.9, 12.4, 34.5
    s = _cyl(6.0, thread - ev(doc, "Design.rp_t"), (x, yb, z), out)
    s = s.fuse(_cyl(8.0, 2.0, (x, yb, z), out))
    s = s.cut(_cyl(3.6, 5.0, (x, yb - 1.0, z), out))
    s = s.fuse(_cyl(body_d, body_l, (x, yi - body_l, z), out))
    _feature(doc, g, pre + "MicJack", s.removeSplitter(), "black")
    _feature(doc, g, pre + "MicJack_Cable", _cable((x, yi - body_l, z), 3.5, list(runs), bend_r),
             "cable")


def _wedgelock_split(shape, plug):
    """Split a TE connector (STEP frame, mating end at Z max) into housing and
    wedgelock face compounds. TE ships each connector as one fused solid, so
    the wedgelock is found by position: on a plug it is the face plate inside
    the front rim, on a receptacle the floor of the shroud.
    """
    zt = shape.BoundBox.ZMax

    def inner_box(z):
        sec = shape.section(Part.makePlane(400, 400, V(-200, -200, z)))
        wires = sorted((Part.Wire(e) for e in Part.sortEdges(sec.Edges)),
                       key=lambda w: -w.BoundBox.DiagonalLength)
        for w in wires[1:]:
            b = w.BoundBox
            if abs(b.Center.x) < 1.0 and b.XLength > 8 and b.YLength > 6:
                return b
        return None

    if plug:
        box = inner_box(zt - 0.5)
        zlo, zhi = zt - 6.0, zt - 0.5
    else:
        box = None
        for dz in range(10, 24):      # widest section of the shroud cavity
            b = inner_box(zt - dz)
            if b is not None and (box is None or
                                  b.XLength * b.YLength > box.XLength * box.YLength):
                box = b
        zlo, zhi = zt - 30.0, zt - 8.0
    if box is None:
        return shape, None

    def inside(p, inset=0.25):
        return (box.XMin + inset < p.x < box.XMax - inset and
                box.YMin + inset < p.y < box.YMax - inset)

    floors = [f for f in shape.Faces
              if f.Surface.TypeId == "Part::GeomPlane" and f.normalAt(0, 0).z > 0.99
              and zlo < f.CenterOfMass.z < zhi and inside(f.CenterOfMass)]
    if not floors:
        return shape, None
    floor_z = max(floors, key=lambda f: f.Area).CenterOfMass.z
    wl, rest = [], []
    for f in shape.Faces:
        c = f.CenterOfMass
        (wl if inside(c) and floor_z - 3.0 <= c.z <= floor_z + 0.05 else rest).append(f)
    return Part.Compound(rest), Part.Compound(wl)


def add_deutsch(doc, deutsch_dir, plugin_dir, keys=("dtp4", "dtm8", "dtm6"), xs=None, pre="", group=None):
    """TE receptacles in the printed housings, mating plugs seated, cable tails.

    *deutsch_dir* is TrailCurrentCommonCADFiles/Deutsch-CAD; *plugin_dir* is the
    TrailCurrent FreeCAD Tools workbench folder (for the housing frame maths).
    Each receptacle sits in its housing exactly as in the workbench's
    DTxxP.FCStd; the plug is mated at the depth found by interference scan.
    Housings are grey and wedgelocks orange (separate features). One wire leaves
    each cavity and the wires gather into a heat-shrink boot and sleeve.
    *xs* maps a key to its centre-X sheet expression (default Design.<key>_x),
    *pre* prefixes every object name, and *group* takes everything (default
    Hw_Deutsch and Hw_Harness).
    """
    import os
    import sys
    if plugin_dir not in sys.path:
        sys.path.append(plugin_dir)
    import deutsch_housing_geometry as dhg
    g = group or _group(doc, "Hw_Deutsch")
    gp = group or _group(doc, "Hw_Harness")
    yb = ev(doc, "Design.y_back")
    zs = ev(doc, "Design.shelf_top")
    out = []
    for key in keys:
        rec, plug, var, depth, off, role = DEUTSCH[key]
        role = pre + role
        spin, flip = DEUTSCH_MATE.get(key, (0.0, "Y"))
        stale = ["%s_Receptacle" % role, "%s_Receptacle_Wedgelock" % role, "%s_Plug" % role,
                 "%s_Plug_Wedgelock" % role, "%s_Cable" % role, "%s_Boot" % role]
        stale += [o.Name for o in doc.Objects if o.Name.startswith("%s_Wire" % role)]
        for n in stale:
            if doc.getObject(n) is not None:
                doc.removeObject(n)
        x = ev(doc, (xs or {}).get(key, "Design.%s_x" % key))
        anchor = dhg.edge_anchor(V(x, yb, zs), V(0, -1, 0), var)
        H = dhg.housing_matrix(anchor, V(-1, 0, 0), V(0, -1, 0), V(0, 0, 1))
        T = App.Matrix()
        T.move(V(*off))
        R = App.Matrix()
        R.rotateX(math.pi / 2)
        Z = App.Matrix()
        Z.rotateZ(math.radians(spin))
        W = H.multiply(T.multiply(R.multiply(Z)))   # receptacle STEP frame -> world
        r, rw = _wedgelock_split(Part.read(os.path.join(deutsch_dir, rec)), False)
        r.transformShape(W)
        _feature(doc, g, "%s_Receptacle" % role, r, "deutsch")
        if rw is not None:
            rw.transformShape(W)
            _feature(doc, g, "%s_Receptacle_Wedgelock" % role, rw, "wedgelock")
        M = App.Matrix()
        M.move(V(0, 0, depth))
        F = App.Matrix()
        (F.rotateX if flip == "X" else F.rotateY)(math.pi)
        P = W.multiply(M.multiply(F))           # plug STEP frame -> world, mated
        s, sw = _wedgelock_split(Part.read(os.path.join(deutsch_dir, plug)), True)
        s.transformShape(P)
        pl = _feature(doc, gp, "%s_Plug" % role, s, "deutsch")
        if sw is not None:
            sw.transformShape(P)
            _feature(doc, gp, "%s_Plug_Wedgelock" % role, sw, "wedgelock")
        wires, boot, end, dia = _harness(key, P)
        for i, (w, c) in enumerate(wires):
            _feature(doc, gp, "%s_Wire%d" % (role, i + 1), w, c)
        _feature(doc, gp, "%s_Boot" % role, boot, "cable")
        _feature(doc, gp, "%s_Cable" % role,
                 _cable((end.x, end.y - 1.0, end.z), dia, [(0, 16, 0), (0, 0, -45)], bend_r=12.0), "cable")
        out.append("%s Y %.1f..%.1f" % (role, r.BoundBox.YMin, r.BoundBox.YMax))
    return ", ".join(out)


# ---------------------------------------------------------------- modules
#
# Vendor STEP models keep their colours only through the GUI importer, so
# these stages need the GUI. Each model is reduced to one Part::Feature per
# colour (Radxa's Q6A model is about 1,300 solids), which also exports to
# glTF with one material each.

Q6A_ORIGIN = (58.6789, 27.4646, 0.0)   # PCB corner (HDMI side, GPIO end) in Radxa's STEP frame
# Radxa's model carries no colours, so parts are coloured by name, matched
# against photos of the board: dark green PCB, steel connector shells, tan
# capacitors, everything else black.
Q6A_RULES = (
    (r"^RS701_V1_\d*$", (0.10, 0.27, 0.15)),                        # PCB
    (r"^(HDMI|484060001|LPJG0926|USB-16PIN|TF-008|SHELL|MICRO-RFB01)",  # shells, u.FL
     (0.78, 0.78, 0.76)),
    (r"^C\d*$", (0.60, 0.48, 0.32)),                                 # capacitors
    (r"^2P0(402|201)R", (0.42, 0.40, 0.37)),                          # 0402/0201 passives
    (r"", (0.07, 0.07, 0.075)),                                       # ICs, headers, jacks
)
BUCK_RECOLOUR = {                      # the vendor model is grey; the module is a blue Mini560-style board
    (0.68, 0.71, 0.74): (0.05, 0.22, 0.60),   # PCB
    (0.57, 0.57, 0.57): (0.18, 0.18, 0.19),   # moulded inductor
    (1.0, 1.0, 1.0): (0.80, 0.80, 0.78),      # tinned castellations
}


def _colour_groups(step, rules=None):
    """[(rgb, compound of faces in world position)] for a STEP file, one per colour.

    Colours come from the STEP, or with *rules* ((label regex, rgb), ...) from
    each part's name, first match wins.
    """
    import re
    import ImportGui
    if not App.GuiUp:
        return [((0.5, 0.5, 0.5), Part.read(step))]
    tmp = App.newDocument("StepColours")
    try:
        ImportGui.insert(step, tmp.Name)
        groups = {}
        for o in tmp.Objects:
            if o.TypeId != "Part::Feature" or o.Shape.isNull():
                continue
            sh = o.Shape.copy()
            sh.Placement = o.getGlobalPlacement()
            if not sh.BoundBox.isValid() or sh.BoundBox.DiagonalLength > 1e4:
                continue
            faces = sh.Faces
            if rules:
                cols = [next(c for rx, c in rules if re.match(rx, o.Label))]
            else:
                cols = [m.DiffuseColor[:3] for m in o.ViewObject.ShapeAppearance]
            for i, f in enumerate(faces):
                c = cols[i] if len(cols) == len(faces) else cols[0]
                key = tuple(round(v, 2) for v in c)
                groups.setdefault(key, []).append(f)
        return [(k, Part.Compound(v)) for k, v in sorted(groups.items(), key=lambda kv: -len(kv[1]))]
    finally:
        App.closeDocument(tmp.Name)


def _ref_group(doc, name, step, base, recolour=None, rules=None):
    """Colour-grouped reference model in its own group, moved by *base*."""
    g = doc.getObject(name)
    if g is not None:
        for o in list(g.Group):
            doc.removeObject(o.Name)
    else:
        g = doc.addObject("App::DocumentObjectGroup", name)
    for i, (rgb, comp) in enumerate(_colour_groups(step, rules)):
        f = doc.addObject("Part::Feature", "%s_%02d" % (name, i))
        f.Shape = comp
        f.Placement = App.Placement(V(*base), App.Rotation())
        g.addObject(f)
        if App.GuiUp:
            f.ViewObject.ShapeColor = (recolour or {}).get(rgb, rgb)
    return g


def add_sbc(doc, step):
    """Radxa Dragon Q6A on the rails (replaces the earlier Pi 5 reference).

    It is Pi form factor: 85 x 56, the same 58 x 49 holes, HDMI on the front
    edge and USB/Ethernet at +X, so the rails and standoffs are unchanged.
    """
    old = doc.getObject("Ref_Pi5")
    if old is not None:
        doc.removeObject(old.Name)
    z = ev(doc, "Design.ut_z0 + Design.tray_t + Design.rail_h + Design.pi_so")
    base = (ev(doc, "Design.pi_x0") - Q6A_ORIGIN[0], ev(doc, "Design.pi_y0") - Q6A_ORIGIN[1],
            z - Q6A_ORIGIN[2])
    g = _ref_group(doc, "Ref_DragonQ6A", step, base, rules=Q6A_RULES)
    return "q6a %d colour groups" % len(g.Group)


def add_recomputer(doc, step):
    """Seeed reComputer RK3588/RK3576 bare board (envelope STEP from
    TrailCurrentCommonCADFiles/SeeedReComputerRK) in the hidden group
    Variant_ReComputer, with its platform TrayUpperRK, RearPlateRK3588 and
    their hardware. Turned 180 deg about Z: the I/O edge sits flush against
    the rear plate, its ports through the plate's openings; the 40-pin header
    faces the front. Build the two bodies first."""
    g = _group(doc, "Variant_ReComputer", "Variant_ReComputer")
    keep = ("RearPlateRK3588", "TrayUpperRK", "Hw_ReComputer", "Hw_DeutschRK", "Hw_WiringRK")
    for o in list(g.Group):
        if o.Name not in keep:
            _remove_tree(doc, o)
    for name in keep[:2]:
        b = doc.getObject(name)
        if b is not None and b not in g.Group:
            g.addObject(b)
    rot = App.Rotation(V(0, 0, 1), 180)
    base = V(0, ev(doc, "Design.rc_y"), ev(doc, "Design.rc_z"))
    for i, so in enumerate(Part.read(step).Solids):
        f = doc.addObject("Part::Feature", "Ref_ReComputer_%02d" % i)
        f.Shape = so
        f.Placement = App.Placement(base, rot)
        g.addObject(f)
        _paint(f, (0.3, 0.3, 0.32) if so.BoundBox.ZMin < -0.01 or so.BoundBox.ZMax > 20 else (0.6, 0.6, 0.62))
    return "Variant_ReComputer: %d envelope solids" % len([o for o in g.Group if o.Name.startswith("Ref_")])


def add_recomputer_hardware(doc):
    """Board screws, the platform lip's screws, the three SMAs on
    RearPlateRK3588 and the board's audio lead to the amplifier, in
    Variant_ReComputer (hidden with it)."""
    g = _clear_group(doc, "Hw_ReComputer")
    top = _group(doc, "Variant_ReComputer", "Variant_ReComputer")
    if g not in top.Group:
        hw = doc.getObject("Hardware")
        if hw is not None and g in hw.Group:
            hw.removeObject(g)
        top.addObject(g)
    z_top = ev(doc, "Design.rc_top")
    for i, (x, y) in enumerate(_rk_holes()):
        fastener(doc, g, "RK_BoardScrew%d" % i, "ISO7049-C", "ST2.9", (ev(doc, x), ev(doc, y), z_top),
                 length=9.5, colour="zinc")
    yb = ev(doc, "Design.y_back")
    for i, sx in enumerate((1, -1)):
        fastener(doc, g, "RK_LipScrew%d" % i, "ISO7049-C", "ST2.2",
                 (sx * ev(doc, "Design.rc_lip_x"), yb, ev(doc, "Design.rc_lip_z")),
                 axis=(0, 1, 0), length=9.5, colour="black")
    x, z1, z2 = (ev(doc, "Design." + k) for k in ("rc_io_x", "rc_io_z1", "rc_io_z2"))
    # GNSS (remote active antenna): the pigtail runs forward under the FM
    # tuner, out beside it, to the receiver in front of the board (it is wired
    # to header pins 1, 3, 5 and 6 on the board's front edge)
    _sma(doc, g, None, "RK_GNSS_", 1, x, z2, runs=((0, -25, 0), (8, 0, 0), (0, -45, 0)), bend_r=5.0)
    _fm_tuner(doc, g, x, z1)
    # Wi-Fi pigtail runs forward beside the board
    _sma(doc, g, g, "RK_WiFi_", 1, -x, z1, runs=((0, -35, 0),))
    _rk_audio(doc, g)
    return "Hw_ReComputer %d" % len(g.Group)


# The RK3588's 3.5 mm jack (board model: aud_x0 -37.4, aud_w 9, aud_h 5.5,
# mouth at the header edge, pcb_w / 2 + 0.5). Board turned 180 deg about Z:
# world X, mouth distance in front of the board centre, axis above the PCB top.
RK_AUDIO_JACK = (32.9, 43.0, 2.75)
# The amplifier's JST-XH line inputs, board coordinates (AmplifierBoard sheet:
# xh_x, xh1_y INPUT1, xh2_y INPUT2, header height xh_h, PCB thickness).
AMP_XH = (83.1, 86.45, 114.5, 7.0, 1.6)


def _rk_audio(doc, g):
    """3.5 mm TRS lead from the board's headphone jack (output only, so the
    cabin mic is USB) to the amplifier's JST-XH line inputs: forward across
    the upper tray, down through the front +X wire pass-through, then a Y to
    INPUT2 and INPUT1 so one stereo source drives all four channels."""
    e = lambda k: ev(doc, "Design." + k)
    x, mouth, dz = RK_AUDIO_JACK
    ym, z = e("rc_y") - mouth, e("rc_top") + dz
    plug_l, plug_d, cab = 16.0, 6.5, 3.5
    _feature(doc, g, "RK_Audio_Plug", Part.makeCylinder(plug_d / 2, plug_l, V(x, ym, z), V(0, -1, 0)), "black")
    # pass-through centre and the deck heights
    xs = (e("in_w") - 2 * e("tray_clr")) / 2 - (e("wire_nd") + e("wire_bar")) / 2
    ys = e("wire_y1")
    z_up = e("ut_z0") + e("tray_t") + cab / 2 + 0.5        # lying on the upper tray
    z_lo = e("ut_z0") - cab / 2 - 4.0                      # under the upper tray
    # XH inputs in the enclosure (amplifier board turned -90 deg about Z)
    bx, b1, b2, xh_h, pcb_t = AMP_XH
    x0, y_xh = e("amp_xc") - 64.3, e("amp_yr") - bx
    z_xh = e("lt_z0") + e("tray_t") + e("amp_so") + pcb_t + xh_h    # header top
    xh_plugs = []
    for i, by in enumerate((b2, b1)):
        hx = x0 + by
        xh_plugs.append(hx)
        _feature(doc, g, "RK_Audio_XH%d" % (2 - i), Part.makeBox(9.9, 5.75, 4.0, V(hx - 4.95, y_xh - 2.875, z_xh)), "white")
    z_xp = z_xh + 4.0 + cab / 2                            # cable into the plug tops
    y0 = ym - plug_l
    main = ((0, -8, 0), (0, 0, z_up - z), (0, ys - (y0 - 8), 0), (xs - x, 0, 0), (0, 0, z_lo - z_up),
            (xh_plugs[0] - xs, 0, 0), (0, y_xh - ys, 0), (0, 0, z_xp - z_lo))
    _feature(doc, g, "RK_Audio_Cable", _cable((x, y0, z), cab, main, 5.0), "black")
    # the Y's second leg, from above INPUT2 across to INPUT1
    leg = ((xh_plugs[1] - xh_plugs[0], 0, 0), (0, 0, z_xp - z_lo))
    _feature(doc, g, "RK_Audio_Cable2", _cable((xh_plugs[0], y_xh, z_lo), cab, leg, 5.0), "black")


def _fm_tuner(doc, g, x, z):
    """Nooelec NESDR SMArt v5 with its own SMA threaded out through the plate
    (end cap in the plate's inside pocket, panel nut outside), a USB-A
    extension socket on its plug, and a stub FM antenna."""
    out = (0, 1, 0)
    e = lambda k: ev(doc, "Design." + k)
    yb = e("y_back")
    yf = yb - e("rp_t") + e("fm_pocket")          # end cap face, in the pocket
    w, h, l = e("fm_w"), e("fm_h"), e("fm_l")
    body = Part.makeBox(w, l, h, V(x - w / 2, yf - l, z - h / 2))
    _feature(doc, g, "RK_FM_Tuner", body, "black")
    sma = _cyl(6.35, e("fm_sma_l"), (x, yf, z), out).cut(_cyl(4.6, 4.0, (x, yf + e("fm_sma_l") - 4.0, z), out))
    sma = sma.fuse(_hex(8.0, 2.0, (x, yb, z), out))                     # panel nut
    _feature(doc, g, "RK_FM_SMA", sma.removeSplitter(), "brass")
    y0 = yf - l
    plug = Part.makeBox(12.0, e("fm_usb_l"), 4.5, V(x - 6.0, y0 - e("fm_usb_l"), z - 2.25))
    _feature(doc, g, "RK_FM_USBPlug", plug, "zinc")
    ext = Part.makeBox(18.0, 30.0, 11.0, V(x - 9.0, y0 - e("fm_usb_l") + 2.0 - 30.0, z - 5.5))
    _feature(doc, g, "RK_FM_USBExtension", ext, "black")
    _feature(doc, g, "RK_FM_USBCable",
             _cable((x, y0 - e("fm_usb_l") - 28.0, z), 4.5, [(0, -18, 0), (0, 0, -14)], 8.0), "cable")
    a = _cyl(9.0, 12.0, (x, yf + e("fm_sma_l") - 2.0, z), out)
    a = a.fuse(Part.makeSphere(5.0, V(x, yf + e("fm_sma_l") + 12.5, z)))
    a = a.fuse(_cyl(10.0, 90.0, (x, yf + e("fm_sma_l") + 12.5, z), (0, 0, 1)))
    a = a.fuse(Part.makeSphere(5.0, V(x, yf + e("fm_sma_l") + 12.5, z + 90.0)))
    _feature(doc, g, "RK_FM_Antenna", a.removeSplitter(), "black")


# Inside runs from the RK plate's Deutsch receptacles, as bundles of their real
# size, so the fit check covers the space the wires need. (role, bundle d,
# bend radius, runs from the receptacle's rear face).
WIRING_RK = (
    # 8 x 20 AWG straight forward into the amplifier's speaker terminals on its rear edge
    ("Speakers", 6.4, 6.0, None),
    # 4 x 12 AWG: across behind the amplifier, then forward beside it (+X) to
    # its power block on the front edge
    ("Power", 8.6, 6.0, ((0, -6.5, 0), ("x", 73.0), ("y", 40.0))),
    # 2 x 20 AWG to the power feed: up over the power bundle, then alongside it
    ("Aux", 4.4, 5.0, ((0, -6.0, 0), ("z", -20.0), ("x", 74.0), ("y", 60.0))),
    # 6 x 20 AWG: across behind the amplifier (-X), back up through the rear
    # wire slot, then forward beside the board to its header
    ("CAN", 5.7, 5.0, ((0, -9.0, 0), ("x", -78.0), ("y", 140.0), ("z", 8.0), ("y", 92.0), ("x", -67.0))),
)


def add_wiring_rk(doc):
    """Bundles from the RK plate's Deutsch receptacles to where their wires go
    (Variant_ReComputer, Hw_WiringRK). Each starts on its receptacle's rear
    face, on the plug axis."""
    g = _clear_group(doc, "Hw_WiringRK")
    top = _group(doc, "Variant_ReComputer", "Variant_ReComputer")
    if g not in top.Group:
        hw = doc.getObject("Hardware")
        if hw is not None and g in hw.Group:
            hw.removeObject(g)
        top.addObject(g)
    amp_back = ev(doc, "Design.amp_yr")
    term_z = ev(doc, "Design.lt_z0 + Design.tray_t + Design.amp_so") + 1.6 + 4.0   # terminal wire entries
    for role, d, br, runs in WIRING_RK:
        rec = doc.getObject("RK_%s_Receptacle" % role).Shape.BoundBox
        boot = doc.getObject("RK_%s_Boot" % role).Shape.BoundBox
        p = V(boot.Center.x, rec.YMin, boot.Center.z)
        if runs is None:     # straight to the terminal block
            vec = [(0, amp_back + 0.5 - p.y, term_z - p.z)]
        else:
            vec, q = [], V(p)
            for r in runs:
                if isinstance(r[0], str):          # ("x"|"y"|"z", absolute target)
                    k = "xyz".index(r[0])
                    v = [0.0, 0.0, 0.0]
                    v[k] = r[1] - q[k]
                else:
                    v = list(r)
                vec.append(tuple(v))
                q = q + V(*v)
        _feature(doc, g, "RK_%s_Inside" % role, _cable((p.x, p.y, p.z), d, vec, bend_r=br), "cable")
    return "Hw_WiringRK %d" % len(g.Group)


def add_deutsch_rk(doc, deutsch_dir, plugin_dir):
    """Receptacles, mated plugs and harness tails for RearPlateRK3588's
    re-centred row (DTM6, DTM8, DTP4, DTM2), in Variant_ReComputer."""
    g = _clear_group(doc, "Hw_DeutschRK")
    top = _group(doc, "Variant_ReComputer", "Variant_ReComputer")
    if g not in top.Group:
        hw = doc.getObject("Hardware")
        if hw is not None and g in hw.Group:
            hw.removeObject(g)
        top.addObject(g)
    row = _deutsch_row(True)
    return add_deutsch(doc, deutsch_dir, plugin_dir, keys=[k for k, _ in row], xs=dict(row),
                       pre="RK_", group=g)


def add_buck(doc, step):
    """Generic buck converter on the upper tray, zip-tied through two slot rows."""
    zt = ev(doc, "Design.ut_z0 + Design.tray_t")
    x, y = ev(doc, "Design.buck_x"), ev(doc, "Design.buck_y")
    g = _ref_group(doc, "Ref_Buck", step, (x, y, zt), BUCK_RECOLOUR)
    top = max(o.Shape.BoundBox.ZMax for o in g.Group)
    # cable tie: over the module, down through the slots either side, under the tray
    gt = _clear_group(doc, "Hw_Modules")
    w, t = 4.8, 1.2
    yp = ev(doc, "Design.row_p")
    y0, y1 = y - yp, y + yp
    zb = ev(doc, "Design.ut_z0") - t
    tie = Part.makeBox(w, y1 - y0 + t, t, V(x - w / 2, y0 - t / 2, top))
    tie = tie.fuse(Part.makeBox(w, y1 - y0 + t, t, V(x - w / 2, y0 - t / 2, zb)))
    for yy in (y0, y1):
        tie = tie.fuse(Part.makeBox(w, t, top - zb + t, V(x - w / 2, yy - t / 2, zb)))
    tie = tie.fuse(Part.makeBox(w + 2.0, 5.0, 3.6, V(x - w / 2 - 1.0, y1 - 5.5, top + t)))
    _feature(doc, gt, "Buck_CableTie", tie.removeSplitter(), "black")
    return "buck %d colour groups, tie" % len(g.Group)


def _aviation_pair(x, z, d, yb, yi):
    """Panel socket and mated plug for a round aviation connector of thread *d*."""
    out = (0, 1, 0)
    sock = _cyl(d + 5.0, 2.0, (x, yb, z), out)                       # front flange
    sock = sock.fuse(_cyl(d - 0.4, 12.0, (x, yb, z), out))          # threaded shroud
    sock = sock.fuse(_cyl(d - 0.4, yb - yi + 4.0, (x, yi - 4.0, z), out))
    sock = sock.fuse(_hex(d + 4.0, 3.0, (x, yi - 3.0, z), out))     # panel nut inside
    sock = sock.fuse(_cyl(d - 5.0, 8.0, (x, yi - 12.0, z), out))    # solder cups
    insert = _cyl(d - 2.4, 1.0, (x, yb + 10.6, z), out)
    plug = _cyl(d + 3.5, 13.0, (x, yb + 3.0, z), out)               # coupling nut
    for k in range(6):                                               # knurl rings
        plug = plug.cut(_cyl(d + 4.5, 0.6, (x, yb + 4.5 + 2.0 * k, z), out)
                        .cut(_cyl(d + 2.9, 0.6, (x, yb + 4.5 + 2.0 * k, z), out)))
    plug = plug.fuse(_cyl(d + 1.0, 18.0, (x, yb + 16.0, z), out))
    plug = plug.fuse(Part.makeCone((d + 1.0) / 2, 4.0, 10.0, V(x, yb + 34.0, z), V(*out)))
    return sock.removeSplitter(), insert, plug.removeSplitter()


def add_aviation(doc):
    """Concept variant: round aviation connectors on RearPlateAviation (hidden)."""
    g = _clear_group(doc, "Hw_Aviation")
    top = _group(doc, "Variant_Aviation", "Variant_Aviation")
    if g not in top.Group:
        hw = doc.getObject("Hardware")
        if hw is not None and g in hw.Group:
            hw.removeObject(g)
        top.addObject(g)
    plate = doc.getObject("RearPlateAviation")
    if plate is not None and plate not in top.Group:
        top.addObject(plate)
    yb = ev(doc, "Design.y_back")
    yi = yb - ev(doc, "Design.rp_t")
    z = ev(doc, "Design.av_z")
    for key, dkey, role, cable in (("dtp4", "av_pwr_d", "Power", 8.0),
                                   ("dtm8", "av_spk_d", "Speakers", 7.0),
                                   ("dtm6", "av_can_d", "CAN", 6.0)):
        x = ev(doc, "Design.%s_x" % key)
        d = ev(doc, "Design." + dkey) - 0.2
        sock, insert, plug = _aviation_pair(x, z, d, yb, yi)
        _feature(doc, g, "Av_%s_Socket" % role, sock, "nickel")
        _feature(doc, g, "Av_%s_Insert" % role, insert, "black")
        _feature(doc, g, "Av_%s_Plug" % role, plug, "nickel")
        _feature(doc, g, "Av_%s_Cable" % role,
                 _cable((x, yb + 42.0, z), cable, [(0, 22, 0), (0, 0, -40)], bend_r=14.0), "cable")
    return "aviation %d" % len(g.Group)


def tidy(doc):
    """Colour the printed parts, hide sketches/origins, show only each Body's
    Tip, hide the variants and the master Rail."""
    if not App.GuiUp:
        return "no GUI"
    for name, c in COLOURS.items():
        b = doc.getObject(name)
        if b is not None:
            b.ViewObject.ShapeColor = c
            b.Tip.ViewObject.ShapeColor = c
    for o in doc.Objects:
        if o.TypeId in ("Sketcher::SketchObject", "App::Origin", "App::Plane",
                        "App::Line", "App::Point"):
            o.ViewObject.Visibility = False
    for b in [o for o in doc.Objects if o.TypeId == "PartDesign::Body"]:
        for f in b.Group:
            if f.TypeId.startswith("PartDesign::"):
                f.ViewObject.Visibility = (f is b.Tip)
        b.ViewObject.Visibility = b.Name not in VARIANTS + ("Rail",)   # Rail shows through its links
    for gname in VARIANT_GROUPS:
        g = doc.getObject(gname)
        if g is None:
            continue
        for o in [g] + list(g.Group):
            o.ViewObject.Visibility = False
            if o.TypeId == "App::DocumentObjectGroup":
                for c in o.Group:
                    c.ViewObject.Visibility = False
    return "tidy"
