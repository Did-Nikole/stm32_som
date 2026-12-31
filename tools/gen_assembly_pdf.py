#!/usr/bin/env python3
"""
@file gen_assembly_pdf.py
@brief Reusable KiCad 9 fabrication & hand-assembly reference PDF generator.

Produces a high-contrast, A4-landscape vector PDF for fast PC screen reference:
  - Page 1: Front (Top)  — F.Silkscreen (blue) + F.Fab (grey, refs only) + Edge.Cuts (black)
  - Page 2: Back (Bottom, mirrored) — B.Silkscreen (crimson) + B.Fab (grey, refs only) + Edge.Cuts (black)
  - Page 3+: Bill of Materials — combined Designator(s) / Value table

Component values are suppressed on the Front/Back Fab layers by default
(--exclude-value) so only clean component references are shown.

Copyright (c) 2026 OpenAppt NZ Ltd (OpenApptNZ.com)
Author: Nikole, Co-Author: Gemini
Licensed under the MIT License (Attribution Required).
"""

import argparse
import csv
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

from reportlab.lib import colors
from reportlab.lib.pagesizes import A4, landscape
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.pdfgen import canvas
from reportlab.platypus import Paragraph, Table, TableStyle

PAGE_W, PAGE_H = landscape(A4)  # 841.89 x 595.28 pt
HEADER_H = 36.0

ASSEMBLY_LIGHT_THEME = {
    "meta": {"name": "assembly_light", "version": 5},
    "board": {
        "background": "rgb(255, 255, 255)",
        "f_silks": "rgb(0, 70, 160)",
        "b_silks": "rgb(160, 20, 60)",
        "f_fab": "rgb(55, 65, 81)",
        "b_fab": "rgb(55, 65, 81)",
        "edge_cuts": "rgb(0, 0, 0)",
        "pad_plated_hole": "rgb(180, 180, 180)",
        "pad_through_hole": "rgb(90, 90, 90)",
    },
}


def check_dependencies() -> None:
    missing = [tool for tool in ("kicad-cli", "gs", "qpdf", "pdfunite") if shutil.which(tool) is None]
    if missing:
        sys.exit(f"Error: required CLI tool(s) not found in PATH: {', '.join(missing)}")


def nat_key(des: str):
    m = re.match(r"^([A-Za-z]+)(\d+)(.*)$", des.strip())
    if m:
        return (m.group(1), int(m.group(2)), m.group(3))
    return (des.strip(), 0, "")


def format_designators(des_list) -> str:
    """Sort naturally and compress consecutive runs >= 3 (e.g. C1-C16, C23, C24)."""
    items = sorted({d.strip() for d in des_list if d.strip()}, key=nat_key)
    groups = []
    i = 0
    while i < len(items):
        m = re.match(r"^([A-Za-z]+)(\d+)$", items[i])
        if not m:
            groups.append(items[i])
            i += 1
            continue
        prefix, start = m.group(1), int(m.group(2))
        end = start
        j = i + 1
        while j < len(items):
            m2 = re.match(r"^([A-Za-z]+)(\d+)$", items[j])
            if m2 and m2.group(1) == prefix and int(m2.group(2)) == end + 1:
                end += 1
                j += 1
            else:
                break
        if end - start >= 2:
            groups.append(f"{prefix}{start}\u2013{prefix}{end}")
        elif end == start + 1:
            groups.append(f"{prefix}{start}, {prefix}{end}")
        else:
            groups.append(f"{prefix}{start}")
        i = j
    return ", ".join(groups)


def export_kicad_layer_pdf(
    pcb_path: Path,
    layers: str,
    out_pdf: Path,
    xdg_cfg: Path,
    xdg_data: Path,
    mirror: bool = False,
    include_values: bool = False,
) -> None:
    cmd = [
        "kicad-cli", "pcb", "export", "pdf",
        "--layers", layers,
        "--mode-single",
        "--sketch-pads-on-fab-layers",
        "--theme", "assembly_light",
        "-o", str(out_pdf),
    ]
    if mirror:
        cmd.append("--mirror")
    if not include_values:
        cmd.append("--exclude-value")
    cmd.append(str(pcb_path))

    env = os.environ.copy()
    env["XDG_CONFIG_HOME"] = str(xdg_cfg)
    env["XDG_DATA_HOME"] = str(xdg_data)
    subprocess.run(cmd, env=env, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def get_pdf_bbox(pdf_path: Path):
    proc = subprocess.run(
        ["gs", "-q", "-dNOPAUSE", "-dBATCH", "-sDEVICE=bbox", str(pdf_path)],
        capture_output=True,
        text=True,
        check=True,
    )
    output = proc.stdout + "\n" + proc.stderr
    m = re.search(r"%%HiResBoundingBox:\s*([0-9.\-]+)\s+([0-9.\-]+)\s+([0-9.\-]+)\s+([0-9.\-]+)", output)
    if not m:
        m = re.search(r"%%BoundingBox:\s*([0-9.\-]+)\s+([0-9.\-]+)\s+([0-9.\-]+)\s+([0-9.\-]+)", output)
    if not m:
        raise RuntimeError(f"Could not determine bounding box for {pdf_path}")
    return tuple(float(m.group(i)) for i in range(1, 5))


def draw_header(c: canvas.Canvas, left_title: str, right_company: str) -> None:
    c.setFillColor(colors.HexColor("#1E293B"))
    c.rect(0, PAGE_H - HEADER_H, PAGE_W, HEADER_H, stroke=0, fill=1)
    c.setFillColor(colors.white)
    c.setFont("Helvetica-Bold", 13.5)
    c.drawString(18, PAGE_H - 23, left_title)
    c.setFont("Helvetica", 9.5)
    c.setFillColor(colors.HexColor("#CBD5E1"))
    c.drawRightString(PAGE_W - 18, PAGE_H - 22, right_company)


def scale_and_banner(
    in_pdf: Path,
    out_pdf: Path,
    title_text: str,
    company_text: str,
    tmp_dir: Path,
    tag: str,
) -> None:
    x0, y0, x1, y1 = get_pdf_bbox(in_pdf)
    bw, bh = max(x1 - x0, 1.0), max(y1 - y0, 1.0)
    margin_x = 24.0
    margin_bottom = 20.0
    avail_w = PAGE_W - 2 * margin_x
    avail_h = PAGE_H - margin_bottom - HEADER_H - 12.0
    scale = min(avail_w / bw, avail_h / bh)
    tx = (PAGE_W - bw * scale) / 2.0 - x0 * scale
    ty = margin_bottom + (avail_h - bh * scale) / 2.0 - y0 * scale

    scaled_pdf = tmp_dir / f"{tag}_scaled.pdf"
    ps_setup = (
        f"<</PageSize [{PAGE_W:.2f} {PAGE_H:.2f}]>> setpagedevice "
        f"<</BeginPage {{{tx:.4f} {ty:.4f} translate {scale:.6f} {scale:.6f} scale}}>> setpagedevice"
    )
    subprocess.run(
        [
            "gs", "-q", "-dNOPAUSE", "-dBATCH", "-sDEVICE=pdfwrite",
            f"-sOutputFile={scaled_pdf}",
            "-c", ps_setup,
            "-f", str(in_pdf),
        ],
        check=True,
    )

    banner_pdf = tmp_dir / f"{tag}_banner.pdf"
    c = canvas.Canvas(str(banner_pdf), pagesize=(PAGE_W, PAGE_H))
    draw_header(c, title_text, company_text)
    c.save()

    subprocess.run(["qpdf", str(scaled_pdf), "--overlay", str(banner_pdf), "--", str(out_pdf)], check=True)


def load_bom_from_csv(bom_csv: Path):
    rows = []
    with open(bom_csv, newline="", encoding="utf-8-sig") as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames:
            return rows
        fields = {name.strip().lower(): name for name in reader.fieldnames}
        des_col = (
            fields.get("designator")
            or fields.get("designators")
            or fields.get("reference")
            or fields.get("references")
            or fields.get("ref")
        )
        val_col = (
            fields.get("comment")
            or fields.get("value")
            or fields.get("part")
            or fields.get("value / part")
        )
        if not des_col or not val_col:
            raise RuntimeError(
                f"Could not find Designator/Reference and Comment/Value columns in {bom_csv} "
                f"(found: {reader.fieldnames})"
            )
        for r in reader:
            val = (r.get(val_col) or "").strip()
            des_raw = (r.get(des_col) or "").strip()
            des_list = [d.strip() for d in re.split(r"[,;\s]+", des_raw) if d.strip()]
            if not des_list:
                continue
            first_key = nat_key(sorted(des_list, key=nat_key)[0])
            rows.append((first_key, format_designators(des_list), val))
    rows.sort(key=lambda x: x[0])
    return rows


def load_bom_from_pcb(pcb_path: Path):
    """Fallback BOM extraction directly from .kicad_pcb footprints when no BOM CSV exists."""
    text = pcb_path.read_text(encoding="utf-8", errors="replace")
    grouped = defaultdict(list)

    # Split top-level (footprint ...) blocks
    fp_blocks = re.split(r"\n\t\(footprint\s+", text)[1:]
    for block in fp_blocks:
        if "exclude_from_bom" in block or "(dnp yes)" in block:
            continue
        m_ref = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', block)
        m_val = re.search(r'\(property\s+"Value"\s+"([^"]+)"', block)
        if not m_ref or not m_val:
            continue
        ref = m_ref.group(1).strip()
        val = m_val.group(1).strip()
        if not ref or ref.startswith("#") or ref.startswith("H") or ref.startswith("G") or ref.upper().startswith("FID"):
            continue
        grouped[val].append(ref)

    rows = []
    for val, des_list in grouped.items():
        first_key = nat_key(sorted(des_list, key=nat_key)[0])
        rows.append((first_key, format_designators(des_list), val))
    rows.sort(key=lambda x: x[0])
    return rows


def find_bom_csv(pcb_path: Path, explicit_bom: str | None) -> Path | None:
    if explicit_bom:
        p = Path(explicit_bom)
        if not p.is_file():
            sys.exit(f"Error: BOM file not found: {p}")
        return p
    pcb_dir = pcb_path.parent
    for candidate in (
        pcb_dir / "production" / "bom.csv",
        pcb_dir / "bom.csv",
        pcb_dir / f"{pcb_path.stem}_bom.csv",
    ):
        if candidate.is_file():
            return candidate
    return None


def build_bom_pages(rows, title: str, company_text: str, out_pdf: Path, total_pcb_pages: int = 2) -> int:
    """Build 1 or more A4 landscape BOM pages (2 side-by-side tables per page)."""
    styles = getSampleStyleSheet()
    des_style = ParagraphStyle("des", parent=styles["Normal"], fontName="Helvetica-Bold", fontSize=11, leading=14)
    val_style = ParagraphStyle("val", parent=styles["Normal"], fontName="Helvetica", fontSize=11, leading=14)
    hdr_style = ParagraphStyle("hdr", parent=styles["Normal"], fontName="Helvetica-Bold", fontSize=11.5, leading=14, textColor=colors.white)

    rows_per_col = 18
    rows_per_page = rows_per_col * 2
    chunks = [rows[i:i + rows_per_page] for i in range(0, len(rows), rows_per_page)] or [[]]
    total_pages = total_pcb_pages + len(chunks)

    c = canvas.Canvas(str(out_pdf), pagesize=(PAGE_W, PAGE_H))
    margin_x = 22.0
    gap = 18.0
    col_total_w = (PAGE_W - 2 * margin_x - gap) / 2.0
    col_widths = [col_total_w * 0.44, col_total_w * 0.56]

    def draw_subtable(sub_rows, x_left):
        if not sub_rows:
            return
        data = [[Paragraph("Designator(s)", hdr_style), Paragraph("Value / Part", hdr_style)]]
        for _, des_str, val_str in sub_rows:
            data.append([Paragraph(des_str, des_style), Paragraph(val_str, val_style)])
        t = Table(data, colWidths=col_widths)
        style_cmds = [
            ("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#334155")),
            ("GRID", (0, 0), (-1, -1), 0.5, colors.HexColor("#CBD5E1")),
            ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
            ("TOPPADDING", (0, 0), (-1, -1), 6),
            ("BOTTOMPADDING", (0, 0), (-1, -1), 6),
            ("LEFTPADDING", (0, 0), (-1, -1), 8),
            ("RIGHTPADDING", (0, 0), (-1, -1), 8),
        ]
        for idx in range(1, len(data)):
            if idx % 2 == 0:
                style_cmds.append(("BACKGROUND", (0, idx), (-1, idx), colors.HexColor("#F8FAFC")))
        t.setStyle(TableStyle(style_cmds))
        _, th = t.wrapOn(c, col_total_w, PAGE_H - HEADER_H - 40)
        t.drawOn(c, x_left, PAGE_H - HEADER_H - 20 - th)

    for page_idx, chunk in enumerate(chunks):
        page_num = total_pcb_pages + page_idx + 1
        draw_header(
            c,
            f"Page {page_num}/{total_pages} — {title} — Bill of Materials (Designator / Value)",
            company_text,
        )
        mid = (len(chunk) + 1) // 2
        draw_subtable(chunk[:mid], margin_x)
        draw_subtable(chunk[mid:], margin_x + col_total_w + gap)
        c.showPage()

    c.save()
    return len(chunks)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Generate a 3-page high-contrast vector assembly reference PDF from any KiCad 9 .kicad_pcb."
    )
    parser.add_argument("pcb", help="Path to KiCad 9 .kicad_pcb file")
    parser.add_argument("-b", "--bom", default=None, help="Optional BOM CSV (auto-detects production/bom.csv or parses PCB)")
    parser.add_argument("-o", "--output", default=None, help="Output PDF path (default: <pcb_stem>_assembly_ref.pdf)")
    parser.add_argument("--title", default=None, help="Board title shown in header (default: PCB filename)")
    parser.add_argument("--company", default="OpenApptNZ.com — OpenAppt NZ Ltd", help="Right-aligned company/website label")
    parser.add_argument("--no-mirror-back", action="store_true", help="Do not mirror the Back (Bottom) page")
    parser.add_argument("--include-values", action="store_true", help="Show component values on Fab layers (off by default)")
    args = parser.parse_args()

    check_dependencies()

    pcb_path = Path(args.pcb).resolve()
    if not pcb_path.is_file():
        sys.exit(f"Error: PCB file not found: {pcb_path}")

    title = args.title or pcb_path.stem
    if args.output:
        out_pdf = Path(args.output).resolve()
    else:
        prod_dir = pcb_path.parent / "production"
        out_dir = prod_dir if prod_dir.is_dir() else pcb_path.parent
        out_pdf = out_dir / f"{pcb_path.stem}_assembly_ref.pdf"

    bom_csv = find_bom_csv(pcb_path, args.bom)
    if bom_csv:
        print(f"[BOM] Using CSV: {bom_csv}")
        bom_rows = load_bom_from_csv(bom_csv)
    else:
        print(f"[BOM] No BOM CSV found; extracting Designator/Value directly from {pcb_path.name}")
        bom_rows = load_bom_from_pcb(pcb_path)

    with tempfile.TemporaryDirectory(prefix="kicad_asm_pdf_") as tmp_str:
        tmp_dir = Path(tmp_str)
        xdg_cfg = tmp_dir / "xdg_cfg"
        xdg_data = tmp_dir / "xdg_data"
        colors_dir = xdg_cfg / "kicad" / "9.0" / "colors"
        colors_dir.mkdir(parents=True, exist_ok=True)
        (xdg_data / "kicad").mkdir(parents=True, exist_ok=True)
        (colors_dir / "assembly_light.json").write_text(json.dumps(ASSEMBLY_LIGHT_THEME, indent=2), encoding="utf-8")

        front_raw = tmp_dir / "front_raw.pdf"
        back_raw = tmp_dir / "back_raw.pdf"
        page1_pdf = tmp_dir / "page1_front.pdf"
        page2_pdf = tmp_dir / "page2_back.pdf"
        bom_pdf = tmp_dir / "page3_bom.pdf"

        bom_page_count = build_bom_pages(bom_rows, title, args.company, bom_pdf, total_pcb_pages=2)
        total_pages = 2 + bom_page_count

        print(f"[PCB] Exporting Front (F.Silkscreen, F.Fab, Edge.Cuts)...")
        export_kicad_layer_pdf(
            pcb_path, "F.Silkscreen,F.Fab,Edge.Cuts", front_raw, xdg_cfg, xdg_data,
            mirror=False, include_values=args.include_values,
        )
        scale_and_banner(
            front_raw, page1_pdf,
            f"Page 1/{total_pages} — FRONT (TOP): F.Silkscreen (Blue) + F.Fab (Grey) + Edge.Cuts",
            args.company, tmp_dir, "front",
        )

        mirror_back = not args.no_mirror_back
        back_tag = "BACK (MIRRORED)" if mirror_back else "BACK (BOTTOM)"
        print(f"[PCB] Exporting {back_tag} (B.Silkscreen, B.Fab, Edge.Cuts)...")
        export_kicad_layer_pdf(
            pcb_path, "B.Silkscreen,B.Fab,Edge.Cuts", back_raw, xdg_cfg, xdg_data,
            mirror=mirror_back, include_values=args.include_values,
        )
        scale_and_banner(
            back_raw, page2_pdf,
            f"Page 2/{total_pages} — {back_tag}: B.Silkscreen (Crimson) + B.Fab (Grey) + Edge.Cuts",
            args.company, tmp_dir, "back",
        )

        out_pdf.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["pdfunite", str(page1_pdf), str(page2_pdf), str(bom_pdf), str(out_pdf)], check=True)
        print(f"[OK]  Generated {total_pages}-page assembly reference PDF: {out_pdf}")


if __name__ == "__main__":
    main()
