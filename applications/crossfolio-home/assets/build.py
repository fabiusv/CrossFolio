"""Packs the PNGs here, the fonts and the mock books for the home app.

Run from anywhere with Pillow installed. The results are committed, so a normal build does not need this.
"""

from pathlib import Path
import zipfile

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
APP = HERE.parent
FONTS = APP.parents[1] / "lib/EpdFont/builtinFonts/source"
LATIN = sorted([*range(0x20, 0x7F), *range(0xA0, 0x180), *map(ord, "–—‘’“”„…•")])
DIGITS = list(map(ord, "0123456789"))
SIZES = [
    ("SMALL", "NotoSans/NotoSans-Regular.ttf", 17, LATIN),
    ("META", "NotoSans/NotoSans-Regular.ttf", 20, LATIN),
    ("BODY", "NotoSans/NotoSans-Regular.ttf", 24, LATIN),
    ("ROW", "NotoSans/NotoSans-Regular.ttf", 30, LATIN),
    ("BOLD", "NotoSans/NotoSans-SemiBold.ttf", 30, LATIN),
    ("HEAD", "NotoSans/NotoSans-Regular.ttf", 36, LATIN),
    ("SERIF", "NotoSerif/NotoSerif-Regular.ttf", 27, LATIN),
    ("CLOCK", "NotoSans/NotoSans-Regular.ttf", 56, [*DIGITS, ord(":")]),
    ("HUGE", "NotoSans/NotoSans-Regular.ttf", 140, DIGITS),
]
data = bytearray()


def pack(image):
    """1 bit per pixel, rows padded to bytes, set bits are ink."""
    at = len(data)
    data.extend(image.convert("L").point(lambda v: 255 if v < 128 else 0).convert("1").tobytes())
    return at


def glyphs(name, file, size, chars):
    font = ImageFont.truetype(FONTS / file, size)
    rows = []
    for code in chars:
        text = chr(code)
        advance = round(font.getlength(text))
        left, top, right, bottom = font.getbbox(text, anchor="ls")
        w, h = max(0, right - left), max(0, bottom - top)
        at = len(data)
        if w and h:
            image = Image.new("L", (w, h), 255)
            ImageDraw.Draw(image).text((-left, -top), text, font=font, fill=0, anchor="ls")
            pack(image)
        rows.append(f"    Glyph::new({code}, {advance}, {left}, {top}, {w}, {h}, {at}),")
    cap = -font.getbbox("H", anchor="ls")[1]
    return f"pub static {name}: Font = Font {{\n    cap: {cap},\n    glyphs: &[\n" + "\n".join(rows) + "\n    ],\n};\n"


def book(name, title, author, chapters, cover):
    """A small EPUB 2 file with fixed dates, so a rebuild changes nothing."""
    uid = f"crossfolio-mock-{name}"
    page = ('<?xml version="1.0" encoding="utf-8"?>\n<html xmlns="http://www.w3.org/1999/xhtml">'
            "<head><title>{0}</title></head><body><h2>{0}</h2>{1}</body></html>")
    names = [f"c{i}.xhtml" for i in range(len(chapters))]
    files = {
        "META-INF/container.xml": '<?xml version="1.0"?><container version="1.0" '
        'xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="book.opf" '
        'media-type="application/oebps-package+xml"/></rootfiles></container>',
        "book.opf": '<?xml version="1.0" encoding="utf-8"?><package xmlns="http://www.idpf.org/2007/opf" version="2.0" '
        'unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">'
        f'<dc:identifier id="id">{uid}</dc:identifier><dc:title>{title}</dc:title><dc:creator>{author}</dc:creator>'
        '<dc:language>en</dc:language><meta name="cover" content="cover"/></metadata><manifest>'
        '<item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/>'
        '<item id="cover" href="cover.png" media-type="image/png"/>'
        + "".join(f'<item id="{n[:-6]}" href="{n}" media-type="application/xhtml+xml"/>' for n in names)
        + '</manifest><spine toc="ncx">' + "".join(f'<itemref idref="{n[:-6]}"/>' for n in names)
        + "</spine></package>",
        "toc.ncx": '<?xml version="1.0" encoding="utf-8"?><ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" '
        f'version="2005-1"><head><meta name="dtb:uid" content="{uid}"/></head><docTitle><text>{title}</text></docTitle>'
        "<navMap>" + "".join(
            f'<navPoint id="n{i}" playOrder="{i + 1}"><navLabel><text>{c[0]}</text></navLabel><content src="{n}"/></navPoint>'
            for i, (c, n) in enumerate(zip(chapters, names))) + "</navMap></ncx>",
    }
    for n, (heading, paragraphs) in zip(names, chapters):
        files[n] = page.format(heading, "".join(f"<p>{p}</p>" for p in paragraphs))
    target = APP / "books" / f"{name}.epub"
    target.parent.mkdir(exist_ok=True)
    big = HERE / ".cover.png"
    Image.open(cover).convert("L").resize((384, 612), Image.Resampling.NEAREST).save(big)
    with zipfile.ZipFile(target, "w") as out:
        def add(path, body, how=zipfile.ZIP_DEFLATED):
            out.writestr(zipfile.ZipInfo(path, (2026, 1, 1, 0, 0, 0)), body, how)
        add("mimetype", "application/epub+zip", zipfile.ZIP_STORED)
        for path, body in files.items():
            add(path, body)
        add("cover.png", big.read_bytes(), zipfile.ZIP_STORED)
    big.unlink()


def main():
    code = ["// Made by assets/build.py. Do not edit.", "#![allow(clippy::unreadable_literal)]",
            "use crate::draw::{Art, Font, Glyph};", 'pub static DATA: &[u8] = include_bytes!("assets.bin");']
    for path in sorted(HERE.glob("*.png")):
        image = Image.open(path)
        code.append(f"pub const {path.stem.upper()}: Art = Art::new({image.width}, {image.height}, {pack(image)});")
    for font in SIZES:
        code.append(glyphs(*font))
    (APP / "src/assets.rs").write_text("\n".join(code))
    (APP / "src/assets.bin").write_bytes(data)
    print(f"{len(data):,} bytes")

    book("glass-orchard", "The Glass Orchard", "E. Linden", [
        ("The October supper", [
            "Every October, the village held a supper in the old glasshouse. For one evening the pear trees wore strings of paper lanterns, and the long tables ran from the doors all the way to the well.",
            "My grandmother kept the invitation list in a biscuit tin, and every year she added nobody and crossed nobody out. If a name belonged to someone who had moved away, she set a plate for them all the same.",
            "“They know the way,” she said, and went back to polishing the glasses.",
            "That autumn I was twelve, and trusted with the lamps."]),
        ("A place for a stranger", [
            "This year, someone had set a place for a stranger. There was a blue plate, a spoon, and a folded map of the valley. In the margin a small hand had written my name."])],
        HERE / "book0_mid.png")
    book("night-atlas", "Night Atlas", "J. Keller", [
        ("Two in the morning", [
            "At two in the morning, the sky above the station looked like the inside of a watch. Everything moved, though only the man at the telescope seemed to notice.",
            "He had drawn the same patch of sky every night for thirty years. Tonight, for the first time, he reached for the eraser."])],
        HERE / "book1_mid.png")
    book("sea-salt", "Sea Salt", "Alma West", [
        ("The ferry", [
            "The ferry came twice a week. On Tuesdays it brought groceries, letters and the occasional bicycle. On Fridays it brought my sister.",
            "I knew her yellow coat from half a mile away. She stood by the rail with both hands on a box tied up in string."])],
        HERE / "book2_mid.png")


main()
