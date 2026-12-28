//! Pictures and text from assets.bin. The device's three fonts are too few sizes for this design.
use crate::{assets::DATA, sys::*};
use alloc::{string::String, vec::Vec};

pub struct Art {
    w: i16,
    h: i16,
    at: u32,
}
impl Art {
    pub const fn new(w: i16, h: i16, at: u32) -> Self {
        Art { w, h, at }
    }
}
pub struct Glyph {
    code: u16,
    advance: u8,
    left: i8,
    top: i16,
    art: Art,
}
impl Glyph {
    pub const fn new(code: u16, advance: u8, left: i8, top: i16, w: i16, h: i16, at: u32) -> Self {
        Glyph {
            code,
            advance,
            left,
            top,
            art: Art::new(w, h, at),
        }
    }
}
pub struct Font {
    pub cap: i32,
    pub glyphs: &'static [Glyph],
}
impl Font {
    /// Covers Latin letters. ponytail: others show "?", add ranges in assets/build.py when needed.
    fn glyph(&self, c: char) -> &'static Glyph {
        let find = |code: u32| {
            self.glyphs
                .binary_search_by_key(&code, |g| g.code.into())
                .ok()
        };
        &self.glyphs[find(c.into()).or_else(|| find('?'.into())).unwrap_or(0)]
    }
    pub fn width(&self, s: &str) -> i32 {
        s.chars().map(|c| i32::from(self.glyph(c).advance)).sum()
    }
    /// The start of `s` that fits, and whether that is all of it.
    fn cut<'a>(&self, s: &'a str, width: i32) -> (&'a str, bool) {
        let mut x = 0;
        for (at, c) in s.char_indices() {
            x += i32::from(self.glyph(c).advance);
            if x > width {
                return (&s[..at], false);
            }
        }
        (s, true)
    }
    pub fn fit(&self, s: &str, width: i32) -> String {
        match self.cut(s, width) {
            (all, true) => all.into(),
            _ => {
                let mut short = String::from(self.cut(s, width - self.width("…")).0.trim_end());
                short.push('…');
                short
            }
        }
    }
    pub fn wrap(&self, s: &str, width: i32, limit: usize) -> Vec<String> {
        let mut lines: Vec<String> = Vec::new();
        let mut line = String::new();
        for mut word in s.split_whitespace() {
            if !line.is_empty() && self.width(&line) + self.width(" ") + self.width(word) > width {
                lines.push(core::mem::take(&mut line));
            }
            loop {
                let (part, all) = self.cut(word, width);
                if all || part.is_empty() {
                    break;
                }
                lines.push(part.into());
                word = &word[part.len()..];
            }
            if !line.is_empty() {
                line.push(' ');
            }
            line.push_str(word);
        }
        if !line.is_empty() {
            lines.push(line);
        }
        if lines.len() > limit {
            let rest = lines.split_off(limit - 1).join(" ");
            lines.push(self.fit(&rest, width));
        }
        lines
    }
}

#[derive(Clone, Copy)]
pub enum Align {
    Left,
    Center,
    Right,
}

fn bitmap(a: &Art, x: i32, y: i32) {
    let (w, h, at) = (i32::from(a.w), i32::from(a.h), a.at as usize);
    let data = &DATA[at..at + ((w + 7) / 8 * h) as usize];
    dsn_bitmap(
        x,
        y,
        w,
        h,
        data,
        w,
        h,
        DSN_BITMAP_BW,
        DSN_BITMAP_CENTER,
        DSN_BLACK,
        0,
    );
}
/// Centred on the point.
pub fn art(a: &Art, x: i32, y: i32) {
    bitmap(a, x - i32::from(a.w) / 2, y - i32::from(a.h) / 2);
}
/// Left edge at x, centred on y. Gives the right edge.
pub fn art_left(a: &Art, x: i32, y: i32) -> i32 {
    bitmap(a, x, y - i32::from(a.h) / 2);
    x + i32::from(a.w)
}
/// One line with its capitals centred on y. Gives its width.
pub fn text(font: &Font, s: &str, x: i32, y: i32, align: Align, width: i32) -> i32 {
    let s = font.fit(s, width);
    let w = font.width(&s);
    let start = match align {
        Align::Left => x,
        Align::Center => x - w / 2,
        Align::Right => x - w,
    };
    let base = y + font.cap / 2;
    let mut at = start;
    for c in s.chars() {
        let g = font.glyph(c);
        if g.art.w > 0 {
            bitmap(&g.art, at + i32::from(g.left), base + i32::from(g.top));
        }
        at += i32::from(g.advance);
    }
    describe("text", &s, start, base - font.cap, w, font.cap);
    w
}
pub fn fill(x: i32, y: i32, w: i32, h: i32) {
    dsn_fill(x, y, w, h, DSN_BLACK);
}
pub fn frame(x: i32, y: i32, w: i32, h: i32, radius: i32, line: i32) {
    dsn_stroke(x, y, w, h, DSN_BLACK, line, radius, DSN_CORNERS_ALL);
}
pub fn dot(x: i32, y: i32, r: i32) {
    dsn_fill_round(x - r, y - r, 2 * r, 2 * r, DSN_BLACK, r, DSN_CORNERS_ALL);
}
/// Short marks for "which one of how many".
pub fn marks(count: usize, active: usize, y: i32, gap: i32, w: i32) {
    for k in 0..count as i32 {
        let x = 240 + (2 * k - (count as i32 - 1)) * gap / 2;
        let h = if k == active as i32 { 5 } else { 2 };
        fill(x - w / 2, y - h / 2, w, h);
    }
}

/// Names what was drawn, for the screen tests only.
#[cfg(feature = "inspect")]
pub fn describe(kind: &str, label: &str, x: i32, y: i32, w: i32, h: i32) {
    dsn_describe(
        x,
        y,
        w,
        h,
        alloc::format!("{kind}\n{label}\nseen=yes").as_bytes(),
    );
}
#[cfg(not(feature = "inspect"))]
pub fn describe(_: &str, _: &str, _: i32, _: i32, _: i32, _: i32) {}
