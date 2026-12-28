//! The screens, laid out for 480 x 800 as in the design study.
use crate::{
    Home, Mode, Msg,
    assets::*,
    draw::{Align::*, *},
    state::*,
    sys::*,
};
use alloc::{format, string::String, vec, vec::Vec};

const DAYS: [&str; 7] = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
const MONTHS: [&str; 12] = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];
/// Centre, left and right pictures of each cover: books, then the paper, then articles.
static COVERS: [[Art; 3]; 9] = [
    [BOOK0_MID, BOOK0_LEFT, BOOK0_RIGHT],
    [BOOK1_MID, BOOK1_LEFT, BOOK1_RIGHT],
    [BOOK2_MID, BOOK2_LEFT, BOOK2_RIGHT],
    [PAPER_MID, PAPER_LEFT, PAPER_RIGHT],
    [ARTICLE0_MID, ARTICLE0_LEFT, ARTICLE0_RIGHT],
    [ARTICLE1_MID, ARTICLE1_LEFT, ARTICLE1_RIGHT],
    [ARTICLE2_MID, ARTICLE2_LEFT, ARTICLE2_RIGHT],
    [ARTICLE3_MID, ARTICLE3_LEFT, ARTICLE3_RIGHT],
    [ARTICLE4_MID, ARTICLE4_LEFT, ARTICLE4_RIGHT],
];
static TITLES: [Art; 4] = [TITLE0, TITLE1, TITLE2, TITLE3];

fn cover(item: Item) -> &'static [Art; 3] {
    &COVERS[match item {
        Item::Book(k) => k,
        Item::Paper => 3,
        Item::Article(k) => 4 + k,
    }]
}
fn battery(x: i32, y: i32, w: i32, h: i32, percent: i32) {
    frame(x, y, w, h, 3, 2);
    fill(x + w + 1, y + h / 4, 2, h - h / 4 * 2);
    fill(x + 4, y + 4, (w - 8) * percent.clamp(0, 100) / 100, h - 8);
}

impl Home {
    pub fn draw(&mut self) {
        self.hits.clear();
        self.shown = (self.clock, self.minutes(), self.s.timer.running());
        dsn_clear();
        dsn_back_button(0, 0, 0, 0);
        match self.mode {
            Mode::Home => self.dashboard(),
            Mode::Panel => {
                self.dashboard();
                self.panel();
            }
            Mode::Timer => self.timer(),
            Mode::Paper => self.paper(),
            Mode::Story(k) => self.story(k),
            Mode::Messages => self.messages(),
            Mode::Chat(k) => self.chat(k),
        }
    }
    fn hit(&mut self, label: &str, x: i32, y: i32, w: i32, h: i32, msg: Msg) {
        describe("button", label, x, y, w, h);
        self.hits.push(([x, y, w, h], msg));
    }
    fn header(&self, title: &str) {
        art(&BACK, 47, 60);
        text(&BOLD, title, 240, 61, Center, 260);
        dsn_back_button(0, 0, 110, 115);
        describe("button", "Back", 0, 0, 110, 115);
    }
    fn date(&self) -> String {
        self.clock
            .map_or("Clock not set".into(), |(_, [day, month, weekday])| {
                format!(
                    "{} {} {}",
                    DAYS[weekday as usize % 7],
                    day,
                    MONTHS[(month.max(1) as usize - 1) % 12]
                )
            })
    }
    fn percent(&self) -> Option<i32> {
        (self.battery >= 0).then_some(self.battery & 0xff)
    }

    /// Whatever matters right now: icon, name, detail and value. Anything can add an entry.
    pub fn notices(&self) -> Vec<(&'static Art, &'static str, String, String)> {
        let mut all = vec![];
        let timer = &self.s.timer;
        if timer.running() {
            all.push((
                &ST_TIMER,
                "Timer",
                "running".into(),
                format!("{} min", self.minutes()),
            ));
        } else if timer.rang {
            let detail = if timer.pomodoro {
                format!("{} next", timer.name())
            } else {
                "finished".into()
            };
            all.push((&ST_TIMER, "Timer", detail, "Done".into()));
        }
        all.push(match self.clock {
            Some((minute, _)) => {
                let (bus, total) = commute(minute);
                (
                    &ST_BUS,
                    "Uni",
                    format!("Bus {}", hhmm(bus)),
                    format!("{total} min"),
                )
            }
            None => (&ST_BUS, "Uni", "Clock not set".into(), String::new()),
        });
        all.push((&ST_RAIN, "Rain", "from 15:00".into(), "12°".into()));
        all.push((&ST_EVENT, "Lina", "Café Linden".into(), "10:30".into()));
        all.push((&ST_PARCEL, "Parcel", "at the kiosk".into(), "by 18".into()));
        all
    }
    fn status(&mut self) {
        let all = self.notices();
        let active = self.notice % all.len();
        let (icon, name, detail, value) = &all[active];
        frame(30, 52, 420, 78, 12, 2);
        art(icon, 62, 88);
        let end = 94 + text(&ROW, name, 94, 86, Left, 120);
        let room = 432 - text(&BOLD, value, 432, 86, Right, 130) - 12;
        text(&META, detail, end + 12, 88, Left, room - end - 12);
        marks(all.len(), active, 116, 22, 14);
        self.hit("Next status", 30, 52, 420, 78, Msg::Notice(1));
    }
    fn details(&self, item: Item) -> (&'static str, String) {
        match item {
            Item::Paper => (
                "Morning Paper",
                format!("{}  ·  {} unread", self.date(), self.s.unread_articles()),
            ),
            Item::Book(k) => {
                let read = match self.progress[k] {
                    0 => "New".into(),
                    p => format!("{p}%"),
                };
                (BOOKS[k].title, format!("{}  ·  {read}", BOOKS[k].author))
            }
            Item::Article(k) => {
                let from = if self.s.is_saved(k) {
                    "Reading list"
                } else {
                    "Today’s paper"
                };
                (
                    EDITION[k].title,
                    format!("{from}  ·  {}", EDITION[k].section),
                )
            }
        }
    }
    fn carousel(&mut self) {
        let end = art_left(&TITLES[self.s.view as usize], 30, 170);
        art(&CHEVRON, end + 16, 174);
        self.hit("Change view", 0, 138, 400, 62, Msg::View);
        let items = self.s.items();
        let n = items.len();
        if n == 0 {
            text(&ROW, "Nothing here", 240, 300, Center, 420);
        } else {
            let at = self.slide % n;
            let item = items[at];
            if n > 1 {
                if n > 2 {
                    art(&cover(items[(at + 1) % n])[2], 380, 304);
                    self.hit("Next item", 320, 202, 120, 205, Msg::Slide(1));
                }
                art(&cover(items[(at + n - 1) % n])[1], 100, 304);
                self.hit("Previous item", 40, 202, 120, 205, Msg::Slide(-1));
            }
            art(&cover(item)[0], 240, 304);
            let (title, meta) = self.details(item);
            text(&ROW, title, 240, 436, Center, 420);
            if self.undo.is_none() && self.note.is_empty() {
                text(&META, &meta, 240, 470, Center, 420);
            }
            self.hit(title, 170, 202, 140, 282, Msg::Open(item));
            self.hit("Read", 0, 414, 480, 70, Msg::Open(item));
        }
        if self.undo.is_some() {
            text(&META, "Removed  ·  Undo", 240, 470, Center, 420);
            self.hit("Undo", 100, 446, 280, 48, Msg::Undo);
        } else if !self.note.is_empty() {
            text(&META, self.note, 240, 470, Center, 420);
        }
    }
    fn dashboard(&mut self) {
        text(&SMALL, &self.time(), 32, 30, Left, 100);
        if let Some(percent) = self.percent() {
            text(&SMALL, &format!("{percent}%"), 416, 30, Right, 80);
            battery(422, 23, 26, 14, percent);
        }
        self.status();
        self.carousel();

        let due: Vec<usize> = self.due().take(2).collect();
        if due.is_empty() {
            let line = if self.today.is_empty() {
                "Set the clock to see today"
            } else {
                "All clear"
            };
            text(&ROW, line, 98, 532, Left, 352);
            self.hit("Tasks", 0, 499, 480, 66, Msg::Tasks);
        }
        for (j, i) in due.into_iter().enumerate() {
            let y = 532 + 64 * j as i32;
            let title = self.tasks.tasks[i].title.clone();
            art(&OPEN, 53, y);
            text(&ROW, &title, 98, y, Left, 352);
            self.hit("Complete", 0, y - 33, 91, 66, Msg::Complete(i));
            self.hit(&title, 91, y - 33, 389, 66, Msg::Tasks);
        }

        // Three apps a page. New apps go at the end of this list.
        let timer = if self.s.timer.running() {
            format!("{} min", self.minutes())
        } else {
            "Timer".into()
        };
        let apps: [(&Art, &str, Msg); 7] = [
            (&APP_LIST, "Tasks", Msg::Tasks),
            (&APP_TIMER, &timer, Msg::Go(Mode::Timer)),
            (&APP_MESSAGES, "Messages", Msg::Go(Mode::Messages)),
            (&APP_PAPER, "Paper", Msg::Go(Mode::Paper)),
            (&APP_BOOK, "Reading", Msg::Library),
            (&APP_TRANSFER, "Transfer", Msg::Transfer),
            (&APP_SETTINGS, "Settings", Msg::Settings),
        ];
        for (j, (icon, name, msg)) in apps.iter().skip(self.dock * 3).take(3).enumerate() {
            let x = 80 + 160 * j as i32;
            art(icon, x, 697);
            text(&META, name, x, 743, Center, 150);
            if *msg == Msg::Go(Mode::Messages) && self.s.unread != 0 {
                dot(x + 27, 676, 5);
            }
            self.hit(name, x - 80, 670, 160, 92, *msg);
        }
        let pages = apps.len().div_ceil(3);
        marks(pages, self.dock, 780, 32, 20);
        for k in 0..pages as i32 {
            self.hit("App page", 192 + 32 * k, 762, 32, 38, Msg::Dock(k));
        }
    }
    fn panel(&mut self) {
        self.hits.clear();
        dsn_fill(0, 0, 480, 200, DSN_WHITE);
        text(&CLOCK, &self.time(), 30, 70, Left, 300);
        text(&BODY, &self.date(), 32, 134, Left, 300);
        if let Some(percent) = self.percent() {
            battery(403, 60, 39, 20, percent);
            text(&BODY, &format!("{percent}%"), 445, 134, Right, 100);
        }
        fill(0, 190, 480, 4);
        fill(212, 174, 56, 4);
        self.hit("Close", 0, 0, 480, 800, Msg::Go(Mode::Home));
    }

    /// The tab row Todo has too.
    fn tabs(&mut self, names: [&str; 2], active: usize, pick: impl Fn(bool) -> Msg) {
        for (j, name) in names.into_iter().enumerate() {
            let x = 34 + 190 * j as i32;
            let w = text(
                if j == active { &BOLD } else { &ROW },
                name,
                x,
                183,
                Left,
                180,
            );
            if j == active {
                fill(x, 212, w, 4);
            }
            self.hit(name, 190 * j as i32, 138, 190, 91, pick(j == 1));
        }
    }
    fn timer(&mut self) {
        self.header("Timer");
        let minutes = self.minutes();
        let t = self.s.timer.clone();
        self.tabs(["Timer", "Pomodoro"], t.pomodoro.into(), Msg::Pomodoro);
        text(&HUGE, &format!("{minutes}"), 240, 310, Center, 290);
        let fresh = t.left == t.preset * 60;
        let state = match (t.running(), t.left) {
            (true, _) => "Minutes left",
            (_, 0) => "Finished",
            _ if fresh => "Minutes",
            _ => "Paused",
        };
        if t.pomodoro {
            text(&ROW, &t.name(), 240, 416, Center, 400);
            marks(4, t.phase as usize / 2, 500, 30, 16);
        } else {
            text(&ROW, state, 240, 416, Center, 400);
            if !t.running() {
                fill(43, 308, 28, 3);
                art(&PLUS, 423, 310);
                self.hit("One minute less", 0, 260, 110, 100, Msg::Load(t.preset - 1));
                self.hit(
                    "One minute more",
                    370,
                    260,
                    110,
                    100,
                    Msg::Load(t.preset + 1),
                );
            }
            for (j, n) in [5, 15, 25, 45].into_iter().enumerate() {
                let x = 69 + 114 * j as i32;
                let label = format!("{n}");
                text(
                    if n == t.preset { &BOLD } else { &ROW },
                    &label,
                    x,
                    492,
                    Center,
                    100,
                );
                if n == t.preset {
                    fill(x - 25, 519, 50, 4);
                }
                self.hit(&format!("{n} minutes"), x - 57, 441, 114, 106, Msg::Load(n));
            }
        }
        let button = match (t.running(), t.left) {
            (true, _) => "Pause",
            (_, 0) => "Restart",
            _ if fresh => "Start",
            _ => "Resume",
        };
        frame(89, 578, 302, 86, 10, 2);
        text(&BOLD, button, 240, 621, Center, 280);
        self.hit(button, 58, 555, 364, 128, Msg::Start);
        text(&BODY, "Reset", 240, 739, Center, 200);
        self.hit("Reset", 120, 690, 240, 110, Msg::Reset);
    }

    fn bookmark(&mut self, k: usize, at: (i32, i32), area: [i32; 4]) {
        let saved = self.s.is_saved(k);
        art(if saved { &MARKED } else { &MARK }, at.0, at.1);
        self.hit(
            if saved { "Unsave" } else { "Save" },
            area[0],
            area[1],
            area[2],
            area[3],
            Msg::Bookmark(k),
        );
    }
    fn paper(&mut self) {
        self.header("Paper");
        self.tabs(["Digest", "Saved"], self.saved_tab.into(), Msg::Saved);
        let rows: Vec<usize> = (0..EDITION.len())
            .filter(|&k| {
                if self.saved_tab {
                    self.s.is_saved(k)
                } else {
                    k < TODAY
                }
            })
            .collect();
        for (j, &k) in rows.iter().enumerate() {
            // Five saved articles are the most there can be, and fit with smaller steps.
            let y = 284 + if rows.len() > 3 { 88 } else { 120 } * j as i32;
            let a = &EDITION[k];
            let state = match (self.s.finished & (1 << k) != 0, self.s.places[k]) {
                (true, _) => "Read",
                (_, 0) => "New",
                _ => "Resume",
            };
            text(&ROW, a.title, 33, y, Left, 360);
            text(
                &META,
                &format!("{state}  ·  {}", a.brief),
                33,
                y + 38,
                Left,
                360,
            );
            self.hit(a.title, 0, y - 32, 390, 86, Msg::Open(Item::Article(k)));
            self.bookmark(k, (429, y), [390, y - 32, 90, 86]);
        }
        if rows.is_empty() {
            text(&ROW, "No saved articles", 240, 370, Center, 420);
            text(
                &META,
                "Tap the bookmark in the digest.",
                240,
                420,
                Center,
                420,
            );
        }
        let plural = if rows.len() == 1 { "" } else { "s" };
        text(
            &META,
            &format!("{} article{plural}", rows.len()),
            34,
            746,
            Left,
            200,
        );
        text(&META, "Offline 06:00", 448, 746, Right, 200);
    }
    fn story(&mut self, k: usize) {
        let a = &EDITION[k];
        let (page, pages) = (self.s.places[k] as usize, a.pages.len());
        self.header(if self.saved_tab { "Saved" } else { "Digest" });
        self.bookmark(k, (428, 60), [370, 0, 110, 115]);
        let mut y = 160;
        for line in HEAD.wrap(a.title, 420, 2) {
            text(&HEAD, &line, 30, y, Left, 420);
            y += 46;
        }
        text(&META, a.section, 31, y + 2, Left, 420);
        for (j, line) in SERIF.wrap(a.pages[page], 420, 10).iter().enumerate() {
            text(&SERIF, line, 31, y + 66 + 39 * j as i32, Left, 420);
        }
        text(
            &META,
            &format!("{} / {pages}", page + 1),
            240,
            746,
            Center,
            100,
        );
        if page > 0 {
            art(&BACK, 49, 746);
            self.hit("Previous page", 0, 702, 160, 98, Msg::Turn(-1));
        }
        if page + 1 == pages {
            text(&BODY, "Done", 446, 746, Right, 120);
            self.hit("Done", 320, 702, 160, 98, Msg::Finish(k));
        } else {
            art(&FORWARD, 430, 746);
            self.hit("Next page", 320, 702, 160, 98, Msg::Turn(1));
        }
    }

    fn messages(&mut self) {
        self.header("Messages");
        for (k, (name, _, _)) in PEOPLE.into_iter().enumerate() {
            let y = 190 + 124 * k as i32;
            if self.s.unread & (1 << k) != 0 {
                dot(20, y, 6);
            }
            if let Some(last) = self.s.chats[k].last() {
                text(&ROW, name, 34, y, Left, 260);
                text(&META, &last.time, 448, y, Right, 130);
                let you = if last.mine { "You: " } else { "" };
                text(&META, &format!("{you}{}", last.body), 34, y + 40, Left, 414);
            }
            self.hit(name, 0, y - 45, 480, 124, Msg::Go(Mode::Chat(k)));
        }
        text(
            &META,
            "Sample messages, nothing is sent",
            34,
            746,
            Left,
            414,
        );
    }
    /// Newest at the bottom, theirs left and yours right. Older ones fall off the top.
    fn chat(&mut self, k: usize) {
        let name = PEOPLE[k].0;
        self.header(name);
        let mut bottom = 676;
        for m in self.s.chats[k].iter().rev() {
            let lines = BODY.wrap(&m.body, 320, 10);
            let h = 34 * lines.len() as i32 + 22;
            let w = lines
                .iter()
                .map(|l| BODY.width(l))
                .max()
                .unwrap_or(0)
                .max(20)
                + 32;
            let (x, top) = (if m.mine { 450 - w } else { 30 }, bottom - h - 30);
            if top < 110 {
                break;
            }
            frame(x, top, w, h, 18, 2);
            for (j, line) in lines.iter().enumerate() {
                text(&BODY, line, x + 16, top + 28 + 34 * j as i32, Left, 330);
            }
            let (edge, side) = if m.mine { (446, Right) } else { (34, Left) };
            text(&SMALL, &m.time, edge, top + h + 15, side, 200);
            bottom = top - 14;
        }
        frame(30, 698, 420, 70, 35, 2);
        let prompt = format!("Message {name}");
        let shown = if self.note.is_empty() {
            &prompt
        } else {
            self.note
        };
        text(&BODY, shown, 58, 733, Left, 320);
        art(&FORWARD, 416, 733);
        self.hit(&prompt, 30, 698, 420, 70, Msg::Reply(k));
    }
}
