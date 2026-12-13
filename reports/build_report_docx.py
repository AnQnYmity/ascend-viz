from pathlib import Path
from docx import Document
from docx.shared import Pt, Inches
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn

base = Path(r"C:\Users\aQy\Desktop\AscendC_毕设工作区\hardware-studio\reports")
src = base / "阶段性实验报告.md"
dst = base / "阶段性实验报告.docx"
lines = src.read_text(encoding="utf-8").splitlines()
doc = Document()
for section in doc.sections:
    section.top_margin = Inches(0.8)
    section.bottom_margin = Inches(0.8)
    section.left_margin = Inches(0.9)
    section.right_margin = Inches(0.9)
normal = doc.styles["Normal"]
normal.font.name = "Microsoft YaHei"
normal.font.size = Pt(10.5)
normal.element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")

def code_block(text):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Inches(0.2)
    p.paragraph_format.space_after = Pt(4)
    r = p.add_run(text)
    r.font.name = "Consolas"
    r.font.size = Pt(8.5)
    shd = OxmlElement("w:shd")
    shd.set(qn("w:fill"), "F2F2F2")
    p._p.get_or_add_pPr().append(shd)

def add_para(text):
    if not text.strip():
        return
    p = doc.add_paragraph()
    parts = text.strip().split("**")
    for idx, part in enumerate(parts):
        part = part.replace("`", "")
        if part:
            r = p.add_run(part)
            r.bold = (idx % 2 == 1)

def add_table(rows):
    clean = [r for r in rows if not all(c.replace(":", "").replace("-", "").strip() == "" for c in r)]
    if not clean:
        return
    table = doc.add_table(rows=len(clean), cols=len(clean[0]))
    table.style = "Table Grid"
    for i, row in enumerate(clean):
        for j, val in enumerate(row):
            cell = table.cell(i, j)
            cell.text = val
            if i == 0:
                for run in cell.paragraphs[0].runs:
                    run.bold = True
    doc.add_paragraph()

i = 0
para = []
while i < len(lines):
    line = lines[i]
    stripped = line.strip()
    if stripped.startswith("```"):
        if para:
            add_para(" ".join(para)); para = []
        i += 1
        block = []
        while i < len(lines) and not lines[i].strip().startswith("```"):
            block.append(lines[i]); i += 1
        code_block("\n".join(block))
        i += 1
        continue
    if stripped.startswith("|"):
        if para:
            add_para(" ".join(para)); para = []
        rows = []
        while i < len(lines) and lines[i].strip().startswith("|"):
            raw = lines[i].strip().strip("|")
            rows.append([c.strip() for c in raw.split("|")])
            i += 1
        add_table(rows)
        continue
    if stripped.startswith("#"):
        if para:
            add_para(" ".join(para)); para = []
        level = len(stripped) - len(stripped.lstrip("#"))
        text = stripped[level:].strip()
        if text:
            doc.add_heading(text, level=min(level, 3))
        i += 1
        continue
    if stripped.startswith("- "):
        if para:
            add_para(" ".join(para)); para = []
        doc.add_paragraph(stripped[2:].strip(), style="List Bullet")
        i += 1
        continue
    if len(stripped) > 2 and stripped[0].isdigit() and stripped[1:3] == ". ":
        if para:
            add_para(" ".join(para)); para = []
        doc.add_paragraph(stripped[3:].strip(), style="List Number")
        i += 1
        continue
    if not stripped:
        if para:
            add_para(" ".join(para)); para = []
    else:
        para.append(stripped)
    i += 1
if para:
    add_para(" ".join(para))
doc.save(dst)
print(dst)
