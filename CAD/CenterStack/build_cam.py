"""CAM for the Godwit centre-stack stand: one cutter, one CAM job per sheet.

Both stands, the double-DIN one (din) and the Waveshare 10.1in panel one
(dsi), are cut from one ProWood 1/4 in x 2 x 4 ft sheet with the same 1/8 in
O-flute (Makera tool 4); only a 1/8 in bit can cut the panel's M2.5 screw
holes. A variant can list several sheets, one job and file each. See TOOLS
and CAM_VARIANTS.

Builds the FreeCAD CAM jobs in the variant's document (GodwitCenterStack.FCStd
or GodwitCenterStackDSI.FCStd, see build_center_stack.use) and writes one
G-code file per sheet for a LowRider V4 (GRBL) with a Makita RT0701C router
as the spindle.

    import sys; sys.path.insert(0, "<repo>/CAD/CenterStack")
    import build_center_stack as cs, build_cam as bc
    cs.use("din")           # or "dsi"
    bc.build_sheet()        # CAM sheet: feeds, depths, every sheet's size and nest
    bc.build_job()          # one job per sheet: clones, stock, operations
    bc.check_all()          # per sheet: extents, part spacing, depth, outline offset, dogbones, pockets
    bc.post()               # writes cam/<name>__MAKITA-dial<n>.nc, one per sheet

Functions that act on a sheet take its index i (0 = sheet 1); with no index
they act on every sheet.

Everything is an expression:
- Part shapes: every model is a clone of the real Body.
- Nest positions: CAM sheet rows n_<part>_x / n_<part>_y, stacked from the
  part sizes in the Design sheet, so a size change reflows the nest;
  check_nest() confirms the spacing on the real outlines. A nest entry can
  carry a fifth item, 90 or 180, to turn that part about Z.
- Depths, feeds and speeds: also in the CAM sheet.

Operations, in cutting order:
1. Pockets, while the parts are still held by the sheet: the Waveshare knob
   recesses (2 mm) and, on the dsi fascia, the panel's stud seats (1 mm).
2. Holes, slots and openings, with dogbones (on the dsi fascia this includes
   the four 3.4 mm screw holes through the stud seats).
3. Outlines, with dogbones.

There are no holding tabs. Tape or screw the sheet down.
"""

import os
import re

import FreeCAD as App
import Part

import build_center_stack as cs

V = App.Vector
OUT_DIR = os.path.join(cs.HERE, "cam")

# Makita RT0701C dial speeds, tachometer-measured (forum.v1e.com/t/makita-rt0701c-rpms/40651).
MAKITA_DIAL = {1: 9600, 2: 12000, 3: 16500, 4: 21500, 5: 26500, 6: 29500}

# Part extents in their own sketch coordinates: (xmin, xlen, ymin, ylen)
EXT = {
    "Fascia": ("-Design.stack_w / 2", "Design.stack_w", "Design.v_e", "Design.stack_h - Design.v_e"),
    "Side": ("Design.y_sb0", "Design.base_d - Design.y_sb0", "0 mm",
             "Design.thk + Design.stack_h * cos(Design.tilt) - Design.thk * sin(Design.tilt)"),
    "Base": ("-Design.stack_w / 2", "Design.stack_w", "-Design.base_f", "Design.base_d + Design.base_f"),
    "Top": ("-Design.stack_w / 2", "Design.stack_w", "0 mm", "Design.top_w"),
    "Rear": ("-Design.stack_w / 2", "Design.stack_w", "0 mm", "Design.rear_h"),
    "Deck": ("-Design.stack_w / 2", "Design.stack_w", "Design.thk", "Design.cage_d"),
    "Cheek": ("Design.thk", "Design.cage_d", "Design.vdl", "Design.ch_h + 2 * Design.ch_clr + 2 * Design.thk"),
    "DialPlateCrow": ("-Design.pl_w / 2", "Design.pl_w", "Design.v_cl - Design.pl_h / 2", "Design.pl_h"),
    "DialPlateWave": ("-Design.pl_w / 2", "Design.pl_w", "Design.v_cl - Design.pl_h / 2", "Design.pl_h"),
}


def _len(body, axis):
    return "(%s)" % EXT[body][1 if axis == "x" else 3]


COL_A = "CAM.edge_m"
COL_B = "CAM.edge_m + Design.stack_w + CAM.gap"

# instance, body, nest x, nest y. Two columns along the sheet's long (Y) side.
NEST_DIN = [
    ("Fascia", "Fascia", COL_A, "CAM.edge_m"),
    ("Base", "Base", COL_A, "CAM.n_Fascia_y + %s + CAM.gap" % _len("Fascia", "y")),
    ("Top", "Top", COL_A, "CAM.n_Base_y + %s + CAM.gap" % _len("Base", "y")),
    ("DeckA", "Deck", COL_A, "CAM.n_Top_y + %s + CAM.gap" % _len("Top", "y")),
    ("DeckB", "Deck", COL_A, "CAM.n_DeckA_y + %s + CAM.gap" % _len("Deck", "y")),
    ("SideA", "Side", COL_B, "CAM.edge_m"),
    ("SideB", "Side", COL_B, "CAM.n_SideA_y + %s + CAM.gap" % _len("Side", "y")),
    ("Rear", "Rear", COL_B, "CAM.n_SideB_y + %s + CAM.gap" % _len("Side", "y")),
    ("DialCrow", "DialPlateCrow", COL_B, "CAM.n_Rear_y + %s + CAM.gap" % _len("Rear", "y")),
    ("DialWave", "DialPlateWave", COL_B, "CAM.n_DialCrow_y + %s + CAM.gap" % _len("DialPlateCrow", "y")),
    ("CheekA", "Cheek", COL_B, "CAM.n_DialWave_y + %s + CAM.gap" % _len("DialPlateWave", "y")),
    ("CheekB", "Cheek", "CAM.n_CheekA_x + %s + CAM.gap" % _len("Cheek", "x"), "CAM.n_CheekA_y"),
]

# The panel stand: the same two columns as the double-DIN stand, without its
# decks and cheeks.
NEST_DSI = [
    ("Fascia", "Fascia", COL_A, "CAM.edge_m"),
    ("Base", "Base", COL_A, "CAM.n_Fascia_y + %s + CAM.gap" % _len("Fascia", "y")),
    ("Top", "Top", COL_A, "CAM.n_Base_y + %s + CAM.gap" % _len("Base", "y")),
    ("SideA", "Side", COL_B, "CAM.edge_m"),
    ("SideB", "Side", COL_B, "CAM.n_SideA_y + %s + CAM.gap" % _len("Side", "y")),
    ("Rear", "Rear", COL_B, "CAM.n_SideB_y + %s + CAM.gap" % _len("Side", "y")),
    ("DialCrow", "DialPlateCrow", COL_B, "CAM.n_Rear_y + %s + CAM.gap" % _len("Rear", "y")),
    ("DialWave", "DialPlateWave", COL_B, "CAM.n_DialCrow_y + %s + CAM.gap" % _len("DialPlateCrow", "y")),
]

CHECKS_DIN = [
    ("chk_len_a", "=CAM.n_DeckB_y + %s + CAM.tool_r <= CAM.sheet_y" % _len("Deck", "y"), "column A fits the sheet length"),
    ("chk_len_b", "=CAM.n_CheekA_y + %s + CAM.tool_r <= CAM.sheet_y" % _len("Cheek", "y"), "column B fits the sheet length"),
    ("chk_w_side", "=%s + %s + CAM.tool_r <= CAM.sheet_x" % (COL_B, _len("Side", "x")), "sides fit the sheet width"),
    ("chk_w_cheek", "=CAM.n_CheekB_x + %s + CAM.tool_r <= CAM.sheet_x" % _len("Cheek", "x"), "cheeks fit the sheet width"),
    ("chk_slot", "=Design.ws > Design.tool_d + 0.3 mm", "T-joint slots are wider than the cutter"),
]

CHECKS_DSI = [
    ("chk_len_a", "=CAM.n_Top_y + %s + CAM.tool_r + CAM.edge_min <= CAM.sheet_y" % _len("Top", "y"),
     "column A fits the sheet length"),
    ("chk_len_b", "=CAM.n_DialWave_y + %s + CAM.tool_r + CAM.edge_min <= CAM.sheet_y" % _len("DialPlateWave", "y"),
     "column B fits the sheet length"),
    ("chk_w_side", "=%s + %s + CAM.tool_r + CAM.edge_min <= CAM.sheet_x" % (COL_B, _len("Side", "x")),
     "sides fit the sheet width"),
    ("chk_seat", "=Design.seat_d > Design.tool_d + 1 mm", "the stud seats leave the pocket a path to cut"),
    ("chk_hole", "=Design.hole_d > Design.tool_d + 0.1 mm", "the M2.5 holes are bigger than the cutter, so the hole pass cuts them"),
]

# Per variant: what it is, and one entry per sheet. Each sheet becomes its own
# CAM job and G-code file. Per sheet: job label, op-name suffix, stock size rows
# (aliases sx/sy), output names, the G-code header's stock and set-up lines.
# One bit for both stands: the 1/8 in O-flute cuts the panel's M2.5 holes, and
# in the double-DIN stand it cuts the same 7 mm T-joint slots as a 1/4 in bit.
FILE_NOTE = ("One bit for the whole file, no tool change: Makera tool 4, 3.175 x 25 mm. 1/8in collet "
             "gripping the SHANK only, about 27 mm of bit showing. Never grip the flutes.")
SHEET_2X4 = [("sheet_x", "603 mm", "sheet width along machine X (23.75 in actual; the listing allows 1/4 in under 24)"),
             ("sheet_y", "1213 mm", "sheet length along machine Y (47.75 in actual)")]
STOCK_2X4 = "Stock: ProWood 1/4 in x 2 ft x 4 ft sande panel (thickness is Design.thk)"

CAM_VARIANTS = {
    "din": dict(what="Godwit centre-stack stand (double-DIN)", file_note=FILE_NOTE, sheets=[
        dict(label="CenterStack sheet [2x4 ProWood]", sfx="",
             sx="sheet_x", sy="sheet_y", stock_head=STOCK_2X4, stock=SHEET_2X4,
             nc="CenterStack_sheet1__1of1_T4-Makera-1-8in-O-flute-25mm__MAKITA-dial2.nc",
             dxf="CenterStack_sheet1_nest.dxf", svg="nest.svg",
             parts_line="all {n} parts from one ProWood 1/4in x 2ft x 4ft sande panel.",
             lay="Sheet: long side along machine Y, corner at X0 Y0.",
             pockets="Waveshare knob recesses",
             nest=NEST_DIN, checks=CHECKS_DIN)]),
    "dsi": dict(what="Godwit centre-stack stand for the Waveshare 10.1in DSI panel", file_note=FILE_NOTE, sheets=[
        dict(label="CenterStack DSI sheet [2x4 ProWood]", sfx="",
             sx="sheet_x", sy="sheet_y", stock_head=STOCK_2X4, stock=SHEET_2X4,
             nc="CenterStackDSI_sheet1__1of1_T4-Makera-1-8in-O-flute-25mm__MAKITA-dial2.nc",
             dxf="CenterStackDSI_sheet1_nest.dxf", svg="nest_dsi.svg",
             parts_line="all {n} parts from one ProWood 1/4in x 2ft x 4ft sande panel.",
             lay="Sheet: long side along machine Y, corner at X0 Y0.",
             pockets="display stud seats and Waveshare knob recesses",
             nest=NEST_DSI, checks=CHECKS_DSI)]),
}


def cv():
    return CAM_VARIANTS[cs.VARIANT]


def sheets():
    return cv()["sheets"]


def _sheets(i):
    """Sheet indices to act on: all of them, or just sheet i (0-based)."""
    return range(len(sheets())) if i is None else [i]


def _rot(entry):
    return entry[4] if len(entry) > 4 else 0

# The cutter. tno is its number in the FreeCAD library and the G-code header.
# Makera tool 4, the 3.175 x 25 mm O-flute, for both stands (the user's choice,
# 2026-12-04): it cut the 12.2 mm panel stand that day at these settings.
# Gripped on the shank it sticks out about 27 mm, and a bit bends with the cube
# of its overhang, so the passes stay light: about 1.1 mm at 900 mm/min (0.075
# mm chip load). A 1/4 in through cut (6.2 mm with the overcut) is 6 passes.
_MAKERA_T4 = dict(tno=4, name="Makera 1/8in single-flute O-flute 3.175 x 25 mm, 1/8in shank: tool 4 of the FreeCAD "
                              "library 'Makera Essential Milling Bit Set'",
                  ctrl="T4 Makera 1/8in O-flute 25mm", bit="Makera O-flute 3.175x25 (1 flute)",
                  heading="Tool: Makera 1/8 in single-flute O-flute 3.175 x 25 mm (tool 4 of the FreeCAD library "
                          "'Makera Essential Milling Bit Set'), Makita RT0701C with a 1/8 in collet",
                  dial=2, feed="900 mm/min", plunge="300 mm/min", passes=6, gap="8 mm",
                  # the bit's real geometry, from the Makera library entry for tool 4
                  # ("Makera O-Flute 1F 3.175x25mm"). NEVER leave FreeCAD's default end
                  # mill (30 mm edge, HSS) relabelled. The 50 mm overall length is the
                  # library's assumption (Makera publishes none): measure the bit.
                  geometry=dict(CuttingEdgeHeight="25 mm", Length="50 mm", ShankDiameter="3.175 mm",
                                Material="Carbide"),
                  chip_note="chip load per tooth (0.075 mm = 0.003 in; light for a 1/8 in O-flute at 27 mm stick-out)")
TOOLS = {"din": _MAKERA_T4, "dsi": _MAKERA_T4}


def tool():
    return TOOLS[cs.VARIANT]


def cam_params():
    t = tool()
    rows = []
    for sh in sheets():
        rows.append(("#", sh["stock_head"], ""))
        rows += sh["stock"]
    return rows + [
        ("#", "Spacing", ""),
        ("edge_m", "10 mm", "parts start this far in from the sheet corner at X0 Y0"),
        ("edge_min", "2 mm", "least sheet left between the cutter and any sheet edge"),
        ("gap", t["gap"], "space between parts (cutter + a web)"),
        ("#", t["heading"], ""),
        ("tool_d", "=Design.tool_d", "cutter diameter"),
        ("tool_r", "=tool_d / 2", "cutter radius"),
        ("flutes", "1", "flutes"),
        ("dial", str(t["dial"]), "Makita dial setting"),
        ("rpm", str(MAKITA_DIAL[t["dial"]]), "dial %d = %s rpm (tachometer-measured RT0701C)" % (
            t["dial"], format(MAKITA_DIAL[t["dial"]], ","))),
        ("feed_xy", t["feed"], "cutting feed"),
        ("feed_z", t["plunge"], "plunge feed"),
        ("chipload", "=feed_xy * 60 s / (rpm * flutes)", t["chip_note"]),
        ("#", "Depths (Z0 = top of the sheet at its highest point)", ""),
        ("cut_over", "0.5 mm", "cut this far below the sheet"),
        ("surf_var", "0.5 mm", "how far the lowest spot of the sheet sits below Z0. MEASURE ON YOUR BED"),
        ("cut_depth", "=Design.thk + cut_over + surf_var", "through-cut depth"),
        ("passes", str(t["passes"]), "passes for a through cut"),
        ("step_down", "=cut_depth / passes", "depth per pass"),
        ("safe_z", "5 mm", "safe height"),
        ("clear_z", "10 mm", "clearance height"),
    ]


def doc():
    return App.getDocument(cs.DOC_NAME)


def _q(v):
    return float(getattr(v, "Value", v))


def build_sheet():
    d = doc()
    sh = d.getObject("CAM") or d.addObject("Spreadsheet::Sheet", "CAM")
    sh.clearAll()
    sh.set("A1", "Parameter")
    sh.set("B1", "Value")
    sh.set("C1", "Notes")
    rows = cam_params()
    for k, s in enumerate(sheets()):
        rows.append(("#", "Nest, sheet %d of %d (part corner positions; they follow the Design sheet)" % (
            k + 1, len(sheets())), ""))
        for e in s["nest"]:
            inst, body, x, y = e[:4]
            turn = " (turned %d deg)" % _rot(e) if _rot(e) else ""
            rows.append(("n_%s_x" % inst, "=" + x, "%s (%s)%s left edge" % (inst, body, turn)))
            rows.append(("n_%s_y" % inst, "=" + y, "%s (%s)%s front edge" % (inst, body, turn)))
    rows += [("#", "Checks (each must read 1)", "")] + [c for s in sheets() for c in s["checks"]]
    r = 2
    for alias, value, note in rows:
        if alias == "#":
            sh.set("A%d" % r, "'" + value)
            sh.setStyle("A%d" % r, "bold")
        else:
            sh.set("A%d" % r, alias)
            sh.set("B%d" % r, value if value.startswith("=") else "=" + value)
            sh.setAlias("B%d" % r, alias)
            sh.set("C%d" % r, note)
        r += 1
    sh.setColumnWidth("A", 120)
    sh.setColumnWidth("C", 520)
    d.recompute()
    return [(a, sh.get(a)) for a, _, _ in rows if a.startswith("chk")]


# ----------------------------------------------------------------- job
def _op_view(op, gui_module):
    import Path.Op.Gui.Base as PathOpGui
    if App.GuiUp:
        op.ViewObject.Proxy = PathOpGui.ViewProvider(op.ViewObject, gui_module.Command.res)


def _model_clone(job, body):
    """A job model clone made the way the Job makes its own, without the
    whole-document recompute that freezes the GUI."""
    import Draft
    clone = Draft.clone(body)
    clone.addProperty("App::PropertyString", "PathResource")
    clone.PathResource = "Model"
    if App.GuiUp:
        import Path.Base.Gui.IconViewProvider
        Path.Base.Gui.IconViewProvider.Attach(clone.ViewObject, "BaseGeometry")
        clone.ViewObject.Visibility = False
        clone.ViewObject.Transparency = 80
    job.Model.addObject(clone)
    return clone


def _place(clone, inst, body, rot=0):
    """Put the clone's bounding box corner at (n_<inst>_x, n_<inst>_y), turned
    0, 90 or 180 deg about Z (counter-clockwise). Turned 90, local (x, y) lands at
    (base_x - y, base_y + x); turned 180, at (base_x - x, base_y - y)."""
    xmin, xlen, ymin, ylen = EXT[body]
    clone.Placement = App.Placement(V(), App.Rotation(V(0, 0, 1), rot))
    if rot == 0:
        clone.setExpression("Placement.Base.x", "CAM.n_%s_x - (%s)" % (inst, xmin))
        clone.setExpression("Placement.Base.y", "CAM.n_%s_y - (%s)" % (inst, ymin))
    elif rot == 90:
        clone.setExpression("Placement.Base.x", "CAM.n_%s_x + (%s) + (%s)" % (inst, ymin, ylen))
        clone.setExpression("Placement.Base.y", "CAM.n_%s_y - (%s)" % (inst, xmin))
    elif rot == 180:
        clone.setExpression("Placement.Base.x", "CAM.n_%s_x + (%s) + (%s)" % (inst, xmin, xlen))
        clone.setExpression("Placement.Base.y", "CAM.n_%s_y + (%s) + (%s)" % (inst, ymin, ylen))
    else:
        raise ValueError("nest rotation must be 0, 90 or 180, not %r" % rot)
    clone.setExpression("Placement.Base.z", "-Design.thk")      # sheet top at Z0


def bottom_face(clone):
    """The clone's bottom face: its outer wire is the outline and its inner
    wires are the THROUGH holes only (the knob recesses don't reach it)."""
    zb = clone.Shape.BoundBox.ZMin
    faces = [(i, f) for i, f in enumerate(clone.Shape.Faces)
             if abs(f.BoundBox.ZMin - zb) < 1e-4 and abs(f.BoundBox.ZMax - zb) < 1e-4]
    i, _ = max(faces, key=lambda t: t[1].Area)
    return "Face%d" % (i + 1)


# Blind pockets: (op name, label, Design depth alias, clear the whole outline).
# A PocketShape op cuts every face to its one FinalDepth, so each depth gets
# its own op. The stud seat floors are rings round the screw hole, narrower
# than the 1/8 in cutter, so that op clears the whole disc; the hole pass
# then cuts through its middle.
POCKET_OPS = [
    ("OP_seats", "1. Display stud seats", "seat_pk", True),
    ("OP_recess", "1. Waveshare knob recesses", "ws_pk", False),
]


def pocket_depths():
    """{Design alias: depth} of the blind pockets in this variant's sheet."""
    sh = doc().getObject("Design")
    out = {}
    for _, _, alias, _ in POCKET_OPS:
        try:
            out[alias] = _q(sh.get(alias))
        except Exception:
            pass                       # not in this variant's Design sheet
    return out


def recess_faces(clone, alias=None):
    """Floors of the blind pockets (all of them, or those at one depth alias)."""
    zs = [-d for a, d in pocket_depths().items() if alias in (None, a)]
    return tuple("Face%d" % (i + 1) for i, f in enumerate(clone.Shape.Faces)
                 if any(abs(f.BoundBox.ZMin - z) < 1e-4 and abs(f.BoundBox.ZMax - z) < 1e-4 for z in zs))


def _profile(job, name, label, perimeter, holes):
    from Path.Op import Profile as PProfile
    import Path.Op.Gui.Profile as ProfileGui
    op = PProfile.Create(name, parentJob=job)
    _op_view(op, ProfileGui)
    op.Label = label
    # Every model's face. With no faces at all, Profile cuts only the outer
    # envelope and silently skips every slot and opening.
    op.Base = [(c, (bottom_face(c),)) for c in job.Model.Group]
    op.processPerimeter = perimeter
    op.processHoles = holes
    op.processCircles = holes
    op.Side = "Outside"
    op.Direction = "CCW"
    op.UseComp = True
    op.setExpression("StartDepth", "0 mm")
    op.setExpression("FinalDepth", "-CAM.cut_depth")
    op.setExpression("StepDown", "CAM.step_down")
    op.setExpression("SafeHeight", "CAM.safe_z")
    op.setExpression("ClearanceHeight", "CAM.clear_z")
    return op


def _pockets(job, clones, sfx="", tag=lambda s: s):
    """One pocket op per depth that has faces on this sheet."""
    ops = []
    for name, label, alias, outline in POCKET_OPS:
        if alias not in pocket_depths():
            continue
        base = [(c, recess_faces(c, alias)) for c in clones if recess_faces(c, alias)]
        if base:
            ops.append(_recess(job, base, name + sfx, tag(label), alias, outline))
    return ops


def _recess(job, base, name, label, alias, outline=False):
    from Path.Op import PocketShape as PPocket
    import Path.Op.Gui.PocketShape as PocketGui
    op = PPocket.Create(name, parentJob=job)
    _op_view(op, PocketGui)
    op.Label = label
    op.Base = base
    op.setExpression("StartDepth", "0 mm")
    op.setExpression("FinalDepth", "-Design." + alias)
    op.setExpression("StepDown", "min(Design.%s; CAM.step_down)" % alias)    # never deeper than a profile pass
    op.setExpression("SafeHeight", "CAM.safe_z")
    op.setExpression("ClearanceHeight", "CAM.clear_z")
    op.StepOver = 45
    op.UseOutline = outline          # ignore the floor's inner wires (holes cut later)
    for prop in ("ClearingPattern", "OffsetPattern"):     # renamed between FreeCAD versions
        if prop in op.PropertiesList and "Offset" in op.getEnumerationsOfProperty(prop):
            setattr(op, prop, "Offset")
    return op


def _dogbone(op, name):
    import Path.Dressup.Gui.DogboneII as DB      # Gui variant: attaches the view provider, no task panel
    db = DB.Create(op, name)
    db.Style = "Dogbone"
    db.Incision = "adaptive"
    db.Side = "Left"
    db.Label = op.Label + " + dogbones"
    return db


def _is_job(o):
    return type(getattr(o, "Proxy", None)).__name__ == "ObjectJob"


def find_job(i=0):
    """Sheet i's job. PathJob.Instances() only looks at the ACTIVE document,
    so search this one, by the sheet's label."""
    js = [o for o in doc().Objects if _is_job(o) and o.Label == sheets()[i]["label"]]
    return js[0] if js else None


def op(i, name):
    """Sheet i's operation `name` (OP_holes, Dogbone_outline, ...)."""
    return doc().getObject(name + sheets()[i]["sfx"])


def _protected(d):
    """The design bodies and everything inside them: never removed with a job."""
    keep = set()
    for n in cs.PARTS:
        b = d.getObject(n)
        if b is None:
            continue
        keep.add(b.Name)
        for o in list(getattr(b, "Group", []) or []) + ([b.Origin] if getattr(b, "Origin", None) else []):
            keep.add(o.Name)
            keep.update(x.Name for x in getattr(o, "OutList", []))
    return keep


def remove_jobs():
    """Every CAM job in the document, with its clones, ops, stock and tool bits.
    Also any tool-bit body an older build left behind (they used to be kept:
    every rebuild added an orphan Endmill body to the tree)."""
    d = doc()
    keep = _protected(d)
    names = set()

    def walk(o):
        if o is None or o.Name in names:
            return
        names.add(o.Name)
        for c in getattr(o, "Group", []) or []:
            walk(c)
        for p in ("Stock", "SetupSheet", "Tool", "Model", "Operations", "Tools", "Base", "BitBody", "Origin"):
            v = getattr(o, p, None)
            if isinstance(v, App.DocumentObject):
                walk(v)
        if o.TypeId == "App::Origin":
            for c in o.OutList:
                walk(c)
    for j in [o for o in d.Objects if _is_job(o)]:
        walk(j)
        for o in j.Operations.Group:
            walk(o)
    for o in d.Objects:                 # orphan tool-bit bodies from older builds
        if (o.TypeId == "PartDesign::Body" and o.Name not in keep and not o.InList
                and o.Label.startswith("Endmill")):
            walk(o)
    names -= keep
    while names:
        gone = [n for n in names if d.getObject(n) is None]
        names -= set(gone)
        leaves = [n for n in names if not any(x.Name in names for x in d.getObject(n).InList)]
        if not leaves:
            leaves = list(names)
        for n in leaves:
            o = d.getObject(n)
            if o is not None:
                d.removeObject(n)
            names.discard(n)


def build_job(i=None):
    """Build sheet i's job, or every sheet's. Job.Create and Draft.clone work
    in the ACTIVE document, so make this one active for the build and give the
    previous one back afterwards."""
    prev = App.ActiveDocument.Name if App.ActiveDocument else None
    App.setActiveDocument(doc().Name)
    try:
        if i is None:
            remove_jobs()
        return [_build_job(k) for k in _sheets(i)]
    finally:
        if prev and prev in App.listDocuments():
            App.setActiveDocument(prev)


def _build_job(i):
    import Path.Main.Gui.Job as PathJobGui
    import Path.Main.Stock as PathStock
    d = doc()
    sheet = sheets()[i]
    old = find_job(i)
    if old is not None:
        raise RuntimeError("%s already exists: build_job() with no argument rebuilds every sheet" % sheet["label"])
    nest = sheet["nest"]
    job = PathJobGui.Create([d.getObject(nest[0][1])], None, openTaskPanel=False)   # NOT the App-layer Create
    job.Label = sheet["label"]
    clones = list(job.Model.Group)
    for e in nest[1:]:
        clones.append(_model_clone(job, d.getObject(e[1])))
    for c, e in zip(clones, nest):
        c.Label = "Model-%s" % e[0]
        _place(c, e[0], e[1], _rot(e))
    d.recompute(clones)

    old = job.Stock
    stock = PathStock.CreateBox(job)
    stock.setExpression("Length", "CAM." + sheet["sx"])
    stock.setExpression("Width", "CAM." + sheet["sy"])
    stock.setExpression("Height", "Design.thk")
    stock.setExpression("Placement.Base.x", "0 mm")      # sheet corner at the machine origin
    stock.setExpression("Placement.Base.y", "0 mm")
    stock.setExpression("Placement.Base.z", "-Design.thk")
    job.Stock = stock                 # assign BEFORE removing the old one
    d.removeObject(old.Name)

    # labels must be unique in the document, or FreeCAD appends "001" (and
    # that lands in the G-code comments): tag every sheet after the first
    tag = (lambda s: "%s [sheet %d]" % (s, i + 1)) if sheet["sfx"] else (lambda s: s)
    tc = job.Tools.Group[0]           # retune the job's own controller; never share a ToolBit
    tc.Label = tag(tool()["ctrl"])
    tc.ToolNumber = tool()["tno"]
    tc.Tool.Label = tag(tool()["bit"])
    tc.Tool.setExpression("Diameter", "CAM.tool_d")
    if hasattr(tc.Tool, "Flutes"):
        tc.Tool.setExpression("Flutes", "CAM.flutes")
    for prop, value in tool().get("geometry", {}).items():
        if prop not in tc.Tool.PropertiesList:
            raise RuntimeError("tool bit has no %s property" % prop)
        setattr(tc.Tool, prop, value)
        got = getattr(tc.Tool, prop)                 # read back: a bit can silently keep its default
        ok = (abs(_q(got) - _q(App.Units.Quantity(value))) < 1e-6) if hasattr(got, "Value") else str(got) == value
        if not ok:
            raise RuntimeError("tool bit %s is %s, wanted %s" % (prop, got, value))
    if "geometry" in tool():
        edge, depth = _q(tc.Tool.CuttingEdgeHeight), _q(d.getObject("CAM").get("cut_depth"))
        if edge <= depth:
            raise RuntimeError("cutting edge %.2f mm is not longer than the %.2f mm cut" % (edge, depth))
    tc.setExpression("SpindleSpeed", "CAM.rpm")
    tc.setExpression("HorizFeed", "CAM.feed_xy")
    tc.setExpression("VertFeed", "CAM.feed_z")

    job.PostProcessor = "grbl"
    job.PostProcessorArgs = "--precision=3 --no-line-numbers"
    job.PostProcessorOutputFile = "%D/cam/" + sheet["nc"]

    sfx = sheet["sfx"]
    pockets = _pockets(job, clones, sfx, tag)
    # a hole pass only where a part on this sheet has a hole (sheet 2 of the dsi has none)
    has_holes = any(len(c.Shape.getElement(bottom_face(c)).Wires) > 1 for c in clones)
    holes = _profile(job, "OP_holes" + sfx, tag("2. CUT holes, slots and openings"), False, True) if has_holes else None
    outline = _profile(job, "OP_outline" + sfx, tag("3. CUT outlines"), True, False)
    d.recompute()
    db_h = _dogbone(holes, "Dogbone_holes" + sfx) if holes else None
    db_o = _dogbone(outline, "Dogbone_outline" + sfx)
    cutting = [db_h, db_o] if db_h else [db_o]
    job.Operations.Group = pockets + cutting    # a dressup reorders the group: put it back
    d.recompute()
    for o in pockets + [x for x in (holes, outline, db_h, db_o) if x]:
        if o.Name not in [n + sfx for n in [p[0] for p in POCKET_OPS] + [
                "OP_holes", "OP_outline", "Dogbone_holes", "Dogbone_outline"]]:
            raise RuntimeError("%s got the name %s: an old object still holds its name" % (o.Label, o.Name))
    return job


# --------------------------------------------------------------- checks
def path_extents(job):
    xs, ys, zs = [], [], []
    for op in job.Operations.Group:
        for cmd in getattr(op, "Path", None).Commands if hasattr(op, "Path") else []:
            p = cmd.Parameters
            if cmd.Name in ("G0", "G00", "G1", "G01", "G2", "G02", "G3", "G03"):
                if "X" in p:
                    xs.append(p["X"])
                if "Y" in p:
                    ys.append(p["Y"])
                if "Z" in p:
                    zs.append(p["Z"])
    return min(xs), max(xs), min(ys), max(ys), min(zs)


def _concave_corners(face, which):
    """Concave corners a square-ended mating part must reach: inside corners of
    the outline, or every sharp corner of a hole. Straight-straight only."""
    pts = []
    wires = [face.OuterWire] if which == "outline" else [w for w in face.Wires if not w.isSame(face.OuterWire)]
    for w in wires:
        es = w.OrderedEdges
        vs = [v.Point for v in w.OrderedVertexes]
        n = len(es)
        if n < 3:
            continue
        area = sum(vs[i].x * vs[(i + 1) % n].y - vs[(i + 1) % n].x * vs[i].y for i in range(n)) / 2
        for i in range(n):
            e0, e1 = es[i - 1], es[i]
            if e0.Curve.TypeId != "Part::GeomLine" or e1.Curve.TypeId != "Part::GeomLine":
                continue
            a, b, c = vs[i - 1], vs[i], vs[(i + 1) % n]
            cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x)
            if abs(cross) < 1e-9:
                continue
            if (which == "holes" and cross * area > 0) or (which == "outline" and cross * area < 0):
                pts.append(b)
    return pts


def _segments(op, z_max, arc_step=0.5):
    """Cutting moves at or below z_max as straight segments. Arcs (G2/G3 with
    I/J centre offsets) are split into short chords: treating an arc as one
    chord makes every circular hole look uncut."""
    import math
    segs, last = [], None
    for cmd in op.Path.Commands:
        p = cmd.Parameters
        if cmd.Name not in ("G1", "G01", "G2", "G02", "G3", "G03", "G0", "G00"):
            continue
        cur = V(p.get("X", last.x if last else 0), p.get("Y", last.y if last else 0),
                p.get("Z", last.z if last else 0))
        if last is not None and cmd.Name not in ("G0", "G00") and cur.z <= z_max and last.z <= z_max:
            if cmd.Name in ("G2", "G02", "G3", "G03"):
                c = V(last.x + p.get("I", 0), last.y + p.get("J", 0), last.z)
                rad = math.hypot(last.x - c.x, last.y - c.y)
                a0 = math.atan2(last.y - c.y, last.x - c.x)
                a1 = math.atan2(cur.y - c.y, cur.x - c.x)
                cw = cmd.Name in ("G2", "G02")
                sweep = (a0 - a1) if cw else (a1 - a0)
                sweep %= 2 * math.pi
                if sweep < 1e-9:
                    sweep = 2 * math.pi            # full circle
                n = max(2, int(rad * sweep / arc_step) + 1)
                prev = last
                for i in range(1, n + 1):
                    a = a0 + (-sweep if cw else sweep) * i / n
                    q = V(c.x + rad * math.cos(a), c.y + rad * math.sin(a), last.z + (cur.z - last.z) * i / n)
                    segs.append((prev, q))
                    prev = q
            else:
                segs.append((last, cur))
        last = cur
    return segs


def _dist(p, a, b):
    ab = b - a
    L2 = ab.x ** 2 + ab.y ** 2
    t = 0 if L2 == 0 else max(0, min(1, ((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / L2))
    return ((a.x + t * ab.x - p.x) ** 2 + (a.y + t * ab.y - p.y) ** 2) ** 0.5


def check_corners(op_name, which, i=0):
    """(corners, not cleared, worst gap mm) on sheet i's op's final pass. Arcs in
    the path are checked by their end points only, which is conservative."""
    d = doc()
    job, o = find_job(i), op(i, op_name)
    r = _q(d.getObject("CAM").get("tool_r"))
    zs = [c.Parameters["Z"] for c in o.Path.Commands if "Z" in c.Parameters]
    segs = _segments(o, min(zs) + 1e-6)
    cell, grid = 20.0, {}
    for s in segs:
        for gx in range(int(min(s[0].x, s[1].x) // cell), int(max(s[0].x, s[1].x) // cell) + 1):
            for gy in range(int(min(s[0].y, s[1].y) // cell), int(max(s[0].y, s[1].y) // cell) + 1):
                grid.setdefault((gx, gy), []).append(s)
    n = bad = 0
    worst = 0.0
    for c in job.Model.Group:
        face = c.Shape.getElement(bottom_face(c))
        for p in _concave_corners(face, which):
            near = [s for gx in (-1, 0, 1) for gy in (-1, 0, 1)
                    for s in grid.get((int(p.x // cell) + gx, int(p.y // cell) + gy), [])]
            dist = min([_dist(p, a, b) for a, b in near] or [1e9])
            n += 1
            if dist > r + 0.01:
                bad += 1
                worst = max(worst, dist - r)
    return n, bad, round(worst, 3)


def check_edges(i=None, step=1.0, eps=0.05, tol=0.02):
    """Walk every edge of every part on the final pass. Just outside the
    edge (waste side) must be within one radius of the cutter centre; just
    inside (material side) must not be. Returns (points, missed, gouged, holes
    without a pass), for sheet i or summed over every sheet."""
    if i is None:
        res = [check_edges(k, step, eps, tol) for k in _sheets(None)]
        return (sum(x[0] for x in res), sum(x[1] for x in res), sum(x[2] for x in res),
                [u for x in res for u in x[3]])
    d = doc()
    job = find_job(i)
    r = _q(d.getObject("CAM").get("tool_r"))
    segs = []
    for name in ("Dogbone_holes", "Dogbone_outline"):
        o = op(i, name)
        if o is None:                 # no hole pass on a sheet whose parts have no holes
            continue
        zs = [c.Parameters["Z"] for c in o.Path.Commands if "Z" in c.Parameters]
        segs += _segments(o, min(zs) + 1e-6)
    cell, grid = 10.0, {}
    for s in segs:
        for gx in range(int(min(s[0].x, s[1].x) // cell), int(max(s[0].x, s[1].x) // cell) + 1):
            for gy in range(int(min(s[0].y, s[1].y) // cell), int(max(s[0].y, s[1].y) // cell) + 1):
                grid.setdefault((gx, gy), []).append(s)

    def dmin(p):
        near = [s for gx in (-1, 0, 1) for gy in (-1, 0, 1)
                for s in grid.get((int(p.x // cell) + gx, int(p.y // cell) + gy), [])]
        return min([_dist(p, a, b) for a, b in near] or [1e9])

    n = missed = gouged = 0
    unpassed = []
    bone = r * 2 ** 0.5 + 0.1     # a dogbone legitimately cuts this far along each edge of a concave corner
    for c in job.Model.Group:
        face = c.Shape.getElement(bottom_face(c))
        corners = _concave_corners(face, "outline") + _concave_corners(face, "holes")
        for w in face.Wires:
            hit = False
            for e in w.Edges:
                k = max(2, int(e.Length / step))
                for i in range(1, k):
                    par = e.FirstParameter + (e.LastParameter - e.FirstParameter) * i / k
                    p = e.valueAt(par)
                    t = e.tangentAt(par)
                    nrm = V(-t.y, t.x, 0)
                    a, b = p + nrm * eps, p - nrm * eps
                    pa, pb = V(a.x, a.y, face.BoundBox.ZMin), V(b.x, b.y, face.BoundBox.ZMin)
                    ina, inb = face.isInside(pa, 1e-7, True), face.isInside(pb, 1e-7, True)
                    if ina == inb:
                        continue
                    waste, solid = (b, a) if ina else (a, b)
                    n += 1
                    dw, ds = dmin(waste), dmin(solid)
                    if dw > r + tol:
                        missed += 1
                    else:
                        hit = True
                    if ds < r - tol and not any((V(p.x, p.y, 0) - V(q.x, q.y, 0)).Length < bone
                                                for q in corners):
                        gouged += 1
            if not hit:
                unpassed.append(c.Label)
    return n, missed, gouged, unpassed


def check_nest(i):
    """Closest approach of any two part outlines on sheet i (must be at least
    CAM.gap), and of any part to the sheet edge (must be at least one cutter
    radius plus CAM.edge_min)."""
    cam = doc().getObject("CAM")
    job = find_job(i)
    faces = [(c.Label, Part.Face(c.Shape.getElement(bottom_face(c)).OuterWire)) for c in job.Model.Group]
    pairs = [(faces[a][0], faces[b][0], faces[a][1].distToShape(faces[b][1])[0])
             for a in range(len(faces)) for b in range(a + 1, len(faces))]
    sx, sy = _q(cam.get(sheets()[i]["sx"])), _q(cam.get(sheets()[i]["sy"]))
    edge = min(min(f.BoundBox.XMin, f.BoundBox.YMin, sx - f.BoundBox.XMax, sy - f.BoundBox.YMax) for _, f in faces)
    closest = min(pairs, key=lambda t: t[2]) if pairs else ("-", "-", 1e9)
    gap, need_edge = _q(cam.get("gap")), _q(cam.get("tool_r")) + _q(cam.get("edge_min"))
    return ["closest parts %s / %s %.2f mm apart (gap %.2f): %s" % (
                closest[0], closest[1], closest[2], gap, closest[2] >= gap - 0.01),
            "closest part to a sheet edge %.2f mm (need %.2f): %s" % (edge, need_edge, edge >= need_edge - 0.01)]


def check_all(i=None):
    if i is None:
        return [line for k in _sheets(None) for line in ["-- %s" % sheets()[k]["label"]] + check_all(k)]
    d = doc()
    job = find_job(i)
    cam = d.getObject("CAM")
    r = _q(cam.get("tool_r"))
    sx, sy = _q(cam.get(sheets()[i]["sx"])), _q(cam.get(sheets()[i]["sy"]))
    out = []
    x0, x1, y0, y1, zmin = path_extents(job)
    out.append("path X %.1f..%.1f Y %.1f..%.1f (sheet %.0f x %.0f), min Z %.3f (cut_depth %.3f)" % (
        x0, x1, y0, y1, sx, sy, zmin, _q(cam.get("cut_depth"))))
    ok = x0 >= 0 and y0 >= 0 and x1 <= sx and y1 <= sy
    out.append("inside sheet: %s" % ok)
    out += check_nest(i)
    # outline toolpath one radius outside every part's bounding box
    bb = None
    for c in job.Model.Group:
        bb = c.Shape.BoundBox if bb is None else bb.united(c.Shape.BoundBox)
    o = op(i, "OP_outline")
    xs = [k.Parameters["X"] for k in o.Path.Commands if "X" in k.Parameters]
    ys = [k.Parameters["Y"] for k in o.Path.Commands if "Y" in k.Parameters]
    err = max(abs((bb.XMin - r) - min(xs)), abs((bb.XMax + r) - max(xs)),
              abs((bb.YMin - r) - min(ys)), abs((bb.YMax + r) - max(ys)))
    out.append("outline offset error %.3f mm" % err)
    for name, which in (("Dogbone_holes", "holes"), ("Dogbone_outline", "outline")):
        if op(i, name) is None:
            out.append("%s: none on this sheet (no part has a hole)" % name)
            continue
        out.append("%s: corners %d, not cleared %d, worst %.3f" % ((name,) + check_corners(name, which, i)))
    out += check_pockets(i)
    for o in [op(i, n) for n in [p[0] for p in POCKET_OPS] + ["OP_holes", "OP_outline"]]:
        if o is None:
            continue
        for b, subs in o.Base:
            for s in subs:
                if s.startswith("?"):
                    out.append("STALE face reference %s in %s" % (s, o.Name))
    return out


def check_pockets(i=0, tol=0.02):
    """Every pocket on sheet i is cut at its own depth, its whole floor is
    cleared (points on rings out to the rim lie within one radius of the final
    pass), and the cutter never runs past the rim."""
    import math
    d = doc()
    job = find_job(i)
    tr = _q(d.getObject("CAM").get("tool_r"))
    out = []
    for name, _, alias, _ in POCKET_OPS:
        o = op(i, name)
        if o is None:
            continue
        depth = pocket_depths()[alias]
        zs = [c.Parameters["Z"] for c in o.Path.Commands if "Z" in c.Parameters]
        segs = _segments(o, -depth + 1e-3)       # the op runs at -depth + 1e-6, give or take float noise
        circles = [(cc, r, c.Shape.getElement(f)) for c in job.Model.Group for f in recess_faces(c, alias)
                   for cc, r in _face_circles(c, f)]
        uncleared, overcut = [], []
        for cc, r, face in circles:
            near = [s for s in segs if _dist(cc, *s) < r + tr]
            # 0.5 mm rings out to the rim; only points on the floor itself
            # (the Waveshare floors have a cable hole through their middle)
            pts = [V(cc.x + rr * math.cos(a), cc.y + rr * math.sin(a), face.BoundBox.ZMin)
                   for rr in [k * 0.5 for k in range(int(r / 0.5))] + [r - 0.05]
                   for a in [k * math.pi / 36 for k in range(72)]]
            pts = [p for p in pts if face.isInside(p, 1e-6, True)]
            worst = max([min([_dist(p, a, b) for a, b in near] or [1e9]) - tr for p in pts] or [0])
            if worst > tol:
                uncleared.append((round(cc.x, 1), round(cc.y, 1), round(worst, 3)))
            far = max([max(math.hypot(q.x - cc.x, q.y - cc.y) for q in s) for s in near] or [0])
            if far > r - tr + tol:
                overcut.append((round(cc.x, 1), round(cc.y, 1), round(far - (r - tr), 3)))
        out.append("%s: %d pockets, min Z %.3f (want %.3f), floor not cleared %s, past the rim %s" % (
            name, len(circles), min(zs), -depth, uncleared, overcut))
    return out


def _face_circles(clone, face):
    f = clone.Shape.getElement(face)
    return [(e.Curve.Center, e.Curve.Radius) for e in f.OuterWire.Edges
            if e.Curve.TypeId == "Part::GeomCircle"]


def post(i=None):
    """Write the G-code, one file per sheet, with the Makita dial in the name
    and the header."""
    if i is None:
        return [post(k) for k in _sheets(None)]
    from Path.Post.Processor import PostProcessorFactory
    d = doc()
    sheet = sheets()[i]
    job = find_job(i)
    cam = d.getObject("CAM")
    os.makedirs(OUT_DIR, exist_ok=True)
    args = job.PostProcessorArgs
    job.PostProcessorArgs = args + " --no-show-editor"   # the editor is modal: it would hang the MCP
    prev = App.ActiveDocument.Name if App.ActiveDocument else None
    App.setActiveDocument(d.Name)
    try:
        sections = PostProcessorFactory.get_post_processor(job, job.PostProcessor).export()
    finally:
        job.PostProcessorArgs = args                      # the GUI Post Process button still shows the editor
        if prev and prev in App.listDocuments():
            App.setActiveDocument(prev)
    gcode = "\n".join(g for _, g in sections)
    dial = int(_q(cam.get("dial")))
    rpm = MAKITA_DIAL[dial]
    if abs(rpm - _q(cam.get("rpm"))) > 1:
        raise RuntimeError("CAM.rpm %s is not Makita dial %d's %d rpm" % (cam.get("rpm"), dial, rpm))
    tno = tool()["tno"]
    if not re.search(r"\(\s*M6 T%d\s*\)" % tno, gcode) or re.search(r"\bT(?!%d\b)\d+" % tno, gcode):
        raise RuntimeError("the job's tool number is not T%d" % tno)
    gcode = re.sub(r"\(\s*M6 T\d+\s*\)", "(Tool T%d is installed before this file starts; no M6)" % tno, gcode)
    feed_time = _feed_minutes(gcode)
    head = [
        sheet["nc"],
        "%s: %s" % (cv()["what"], sheet["parts_line"].format(
            n=len(sheet["nest"]), names=", ".join(e[0] for e in sheet["nest"]))),
        "Tool: T%d %s. Chip load %.2f mm." % (tno, tool()["name"], _q(cam.get("chipload"))),
        "Set the Makita dial to %d = %d rpm and switch the router ON before starting. Switch it OFF when the file ends." % (dial, rpm),
        "%s Z0 = top of the sheet at its highest point." % sheet["lay"],
        "Cuts %.2f mm deep: sheet %.2f + cut_over %.2f + surf_var %.2f. No holding tabs: tape or screw the sheet down." % (
            _q(cam.get("cut_depth")), _q(d.getObject("Design").get("thk")), _q(cam.get("cut_over")),
            _q(cam.get("surf_var"))),
        "Order: %s." % ", then ".join(([sheet["pockets"]] if sheet["pockets"] else [])
                                      + (["holes/slots/openings"] if op(i, "Dogbone_holes") else [])
                                      + ["outlines"]),
    ] + ([cv()["file_note"]] if cv().get("file_note") else []) + [
        "Approx. feed time: %d min" % round(feed_time),
    ]
    gcode = "\n".join(_comment(h) for h in head) + "\n" + gcode
    path = os.path.join(OUT_DIR, sheet["nc"])
    with open(path, "w") as fh:
        fh.write(gcode)
    return verify(path)


# FluidNC 4.0.1 gc_execute_line(): `if (strlen(input_line) > 127) return
# Error::LineLengthExceeded;` -- checked BEFORE comments are stripped, so a
# long comment-only line stops a file job with ALARM:17 (GCode Error).
GCODE_MAX_LINE = 127
COMMENT_WRAP = 120


def _comment(text):
    """G-code comment line(s), each at most COMMENT_WRAP characters, wrapped
    at spaces. A comment ends at the FIRST ')', so '(' and ')' inside the
    text become '[' and ']' (a nested '(...)' leaves the rest of the line to
    be parsed as G-code). Both faults stop FluidNC with ALARM:17."""
    import textwrap
    text = text.replace("(", "[").replace(")", "]")
    return "\n".join("(%s)" % t for t in textwrap.wrap(text, COMMENT_WRAP - 2, break_on_hyphens=False))


def check_gcode_lines(g, limit=GCODE_MAX_LINE):
    """Lines a controller would reject: longer than `limit` characters
    COMMENTS INCLUDED (FluidNC's limit is 127), a nested or unbalanced '(',
    text left after a comment closes, or a non-ASCII character."""
    bad = []
    for n, line in enumerate(g.splitlines(), 1):
        depth, outside = 0, ""
        for ch in line:
            if ch == "(":
                if depth:
                    bad.append((n, "nested '('"))
                depth += 1
            elif ch == ")":
                depth -= 1
                if depth < 0:
                    bad.append((n, "stray ')'"))
                    depth = 0
            elif depth == 0:
                outside += ch
        if depth:
            bad.append((n, "unclosed '('"))
        if line.lstrip().startswith("(") and outside.strip():
            bad.append((n, "G-code after a comment: %r" % outside.strip()[:40]))
        if any(ord(ch) > 126 or (ord(ch) < 32 and ch != "\t") for ch in line):
            bad.append((n, "non-ASCII character"))
        if len(line) > limit:
            bad.append((n, "line is %d characters" % len(line)))
    return bad


def _nest_wires(i=0):
    """[(instance, [wire, ...])] of every part's through-cut outline and holes on sheet i."""
    job = find_job(i)
    return [(c.Label.replace("Model-", ""), c.Shape.getElement(bottom_face(c)).Wires) for c in job.Model.Group]


def _recess_circles(i=0):
    """Every blind pocket on sheet i (knob recesses, stud seats)."""
    job = find_job(i)
    return [cr for c in job.Model.Group for f in recess_faces(c) for cr in _face_circles(c, f)]


def nest_dxf(i=None, path=None):
    """R12 DXF of sheet i's nest (or one per sheet), 1:1 mm, sheet corner at
    0,0: layer CUT (through), RECESS (blind pockets: knob recesses 2 mm, stud
    seats 1 mm), SHEET (stock outline). For other CAM software."""
    if i is None:
        return [nest_dxf(k) for k in _sheets(None)]
    path = path or os.path.join(OUT_DIR, sheets()[i]["dxf"])
    cam = doc().getObject("CAM")
    ents = []

    def line(a, b, layer):
        ents.append("0\nLINE\n8\n%s\n10\n%.4f\n20\n%.4f\n30\n0\n11\n%.4f\n21\n%.4f\n31\n0" % (layer, a[0], a[1], b[0], b[1]))

    def circ(c, r, layer):
        ents.append("0\nCIRCLE\n8\n%s\n10\n%.4f\n20\n%.4f\n30\n0\n40\n%.4f" % (layer, c[0], c[1], r))

    for _, wires in _nest_wires(i):
        for w in wires:
            for e in w.Edges:
                if e.Curve.TypeId == "Part::GeomLine":
                    line(e.Vertexes[0].Point, e.Vertexes[-1].Point, "CUT")
                elif e.Curve.TypeId == "Part::GeomCircle" and e.isClosed():
                    circ(e.Curve.Center, e.Curve.Radius, "CUT")
                else:
                    pts = e.discretize(Deflection=0.02)
                    for a, b in zip(pts, pts[1:]):
                        line(a, b, "CUT")
    for c, r in _recess_circles(i):
        circ(c, r, "RECESS")
    sx, sy = _q(cam.get(sheets()[i]["sx"])), _q(cam.get(sheets()[i]["sy"]))
    for a, b in (((0, 0), (sx, 0)), ((sx, 0), (sx, sy)), ((sx, sy), (0, sy)), ((0, sy), (0, 0))):
        line(a, b, "SHEET")
    with open(path, "w") as fh:
        fh.write("0\nSECTION\n2\nHEADER\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n")
        fh.write("\n".join(ents))
        fh.write("\n0\nENDSEC\n0\nEOF\n")
    txt = open(path).read()
    return dict(path=path, lines=txt.count("\nLINE\n"), circles=txt.count("\nCIRCLE\n"))


def nest_svg(i=None, path=None):
    """Picture of sheet i's nest (or one per sheet) for the README."""
    if i is None:
        return [nest_svg(k) for k in _sheets(None)]
    path = path or os.path.join(OUT_DIR, sheets()[i]["svg"])
    cam = doc().getObject("CAM")
    sx, sy = _q(cam.get(sheets()[i]["sx"])), _q(cam.get(sheets()[i]["sy"]))
    k = 0.6                      # px per mm; the sheet's long side runs left to right
    W, H = sy * k + 40, sx * k + 40

    def P(p):                    # true top view turned 90 deg: machine Y to the right, X down
        return 20 + p.y * k, 20 + p.x * k

    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" '
           'font-family="sans-serif">' % (W, H, W, H),
           '<rect width="100%" height="100%" fill="#ffffff"/>',
           '<rect x="20" y="20" width="%.1f" height="%.1f" fill="#ead9b8" stroke="#8a6d3b"/>' % (sy * k, sx * k)]
    for name, wires in _nest_wires(i):
        d = []
        for w in wires:
            pts = w.discretize(Deflection=0.05)
            d.append("M " + " L ".join("%.2f %.2f" % P(p) for p in pts) + " Z")
        out.append('<path d="%s" fill="#c69c5d" fill-rule="evenodd" stroke="#4a3415" stroke-width="0.8"/>' % " ".join(d))
        bb = wires[0].BoundBox
        cx, cy = P(V((bb.XMin + bb.XMax) / 2, (bb.YMin + bb.YMax) / 2, 0))
        out.append('<text x="%.1f" y="%.1f" font-size="13" text-anchor="middle" fill="#2a1d0b">%s</text>' % (cx, cy, name))
    for c, r in _recess_circles(i):
        x, y = P(c)
        out.append('<circle cx="%.2f" cy="%.2f" r="%.2f" fill="none" stroke="#2a6fb0" stroke-dasharray="3 2"/>' % (x, y, r * k))
    ox, oy = P(V(0, 0, 0))
    out.append('<circle cx="%.1f" cy="%.1f" r="4" fill="#c0392b"/>' % (ox, oy))
    out.append('<text x="%.1f" y="%.1f" font-size="12" fill="#c0392b">X0 Y0</text>' % (ox + 6, oy + 14))
    out.append('<text x="%.1f" y="%.1f" font-size="12" fill="#333">machine Y &#8594;</text>' % (W / 2, 14))
    out.append('<text x="4" y="%.1f" font-size="12" fill="#333" transform="rotate(90 4 %.1f)">machine X &#8594;</text>' % (H / 2, H / 2))
    out.append("</svg>")
    with open(path, "w") as fh:
        fh.write("\n".join(out))
    return path


def _feed_minutes(gcode):
    import math
    x = y = z = 0.0
    f = 1.0
    total = 0.0
    for line in gcode.splitlines():
        if line.startswith("("):
            continue
        m = re.match(r"\s*(G0?[0123])\b(.*)", line)
        if not m:
            continue
        vals = dict((k, float(v)) for k, v in re.findall(r"([XYZF])(-?\d+\.?\d*)", m.group(2)))
        nx, ny, nz = vals.get("X", x), vals.get("Y", y), vals.get("Z", z)
        f = vals.get("F", f)
        if m.group(1) not in ("G0", "G00"):
            total += math.dist((x, y, z), (nx, ny, nz)) / f
        x, y, z = nx, ny, nz
    return total


def verify(path):
    """Read the FILE back: units, depth, feeds, extents, operation order."""
    g = open(path).read()
    cam = doc().getObject("CAM")
    xs, ys, zs, fs = [], [], [], set()
    for line in g.splitlines():
        if line.startswith("("):
            continue
        for k, v in re.findall(r"([XYZF])(-?\d+\.?\d*)", line):
            {"X": xs, "Y": ys, "Z": zs}.get(k, []).append(float(v)) if k != "F" else fs.add(float(v))
    bad = check_gcode_lines(g)
    if bad:
        raise RuntimeError("%s has lines a controller would reject: %s" % (os.path.basename(path), bad[:10]))
    return dict(
        path=path, lines=len(g.splitlines()), metric="G21" in g and "G20" not in g, clean_lines=True,
        spindle=re.findall(r"M3 S\d+", g)[:1], feeds=sorted(fs),
        x=(min(xs), max(xs)), y=(min(ys), max(ys)), z=(min(zs), max(zs)),
        expected_min_z=-_q(cam.get("cut_depth")),
        order=re.findall(r"\(Begin operation: (.*?)\)", g),
        minutes=round(_feed_minutes(g)))
