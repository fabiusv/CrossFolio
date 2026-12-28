#![no_std]
#![no_main]
#![forbid(unsafe_code)]
//! CrossFolio's home screen: dashboard, timer, paper and messages, with mock data.
//! Tasks, reading, settings and file transfer open the apps that already do that.
extern crate alloc;
mod assets;
mod draw;
#[allow(dead_code)]
#[path = "../../crossfolio-todo/src/model.rs"]
mod model;
mod state;
#[path = "../../crossfolio-todo/src/store.rs"]
mod store;
mod views;

use alloc::{format, string::String, vec, vec::Vec};
use dessen as sys;
use state::{BOOKS, EDITION, FILE, Item, PEOPLE, REPLY, State, hhmm};
use sys::*;

// PSRAM app: the state file, Todo's snapshot and the wrapped text live here for a moment each.
dessen::heap!(65536);
dessen::stack!(4096);
dessen::main!(run);

/// This app's folder on the card.
fn own_folder() -> String {
    let mut buf = [0; 256];
    let n = dsn_fs_app_dir(&mut buf).max(0) as usize;
    String::from_utf8_lossy(&buf[..n.min(256)])
        .trim_end_matches('/')
        .into()
}
/// Todo's folder, beside this one. Its store.rs reads and writes there.
fn folder() -> String {
    let own = own_folder();
    format!(
        "{}/crossfolio-todo",
        own.rsplit_once('/').map_or("", |(parent, _)| parent)
    )
}

#[derive(Clone, Copy, PartialEq)]
enum Mode {
    Home,
    /// The dashboard under the large clock.
    Panel,
    Timer,
    Paper,
    Story(usize),
    Messages,
    Chat(usize),
}

#[derive(Clone, Copy, PartialEq)]
enum Msg {
    Go(Mode),
    Notice(i32),
    View,
    Slide(i32),
    Open(Item),
    Undo,
    Complete(usize),
    Tasks,
    Dock(i32),
    Library,
    Transfer,
    Settings,
    Load(u32),
    Pomodoro(bool),
    Start,
    Reset,
    Saved(bool),
    Bookmark(usize),
    Turn(i32),
    Finish(usize),
    Reply(usize),
}

#[derive(Clone, Copy)]
enum Swipe {
    Up,
    Down,
    Left,
    Right,
}

struct Home {
    s: State,
    /// What the card holds, to write only changes.
    kept: State,
    mode: Mode,
    slide: usize,
    dock: usize,
    notice: usize,
    /// Reading list and dismissed articles before the last swipe up.
    undo: Option<(Vec<u8>, u8)>,
    saved_tab: bool,
    note: &'static str,
    tasks: model::State,
    readonly: bool,
    today: String,
    /// Read once: opening a book rebuilds the app.
    progress: [i32; 3],
    /// Minute of the day, day of the month, month and weekday.
    clock: Option<(u32, [u8; 3])>,
    battery: i32,
    shown: (Option<(u32, [u8; 3])>, u32, bool),
    hits: Vec<([i32; 4], Msg)>,
}

fn run() -> i32 {
    let mut app = Home::new();
    loop {
        app.draw();
        dsn_refresh();
        app.keep();
        loop {
            let event = dsn_wait_event();
            if event == 0 {
                return 0;
            }
            if app.event(event) {
                break;
            }
        }
    }
}

impl Home {
    fn new() -> Self {
        let mut data = vec![0; FILE];
        let n = dsn_fs_read(Self::file().as_bytes(), &mut data);
        let s = data
            .get(..n.max(0) as usize)
            .and_then(State::decode)
            .unwrap_or_default();
        let today = store::today();
        let (tasks, _, readonly) = store::load(&today);
        let mut app = Home {
            kept: s.clone(),
            s,
            mode: Mode::Home,
            slide: 0,
            dock: 0,
            notice: 0,
            undo: None,
            saved_tab: false,
            note: "",
            tasks,
            readonly,
            today,
            progress: [0, 1, 2].map(progress),
            clock: None,
            battery: 0,
            shown: (None, 0, false),
            hits: Vec::new(),
        };
        app.look();
        app
    }
    fn file() -> String {
        format!("{}/home.dat", own_folder())
    }
    /// ponytail: one file, so losing power during a save resets the mock state. Real data needs
    /// two alternating files, as in Todo's store.rs.
    fn keep(&mut self) {
        if self.s == self.kept {
            return;
        }
        let mut data = vec![0; FILE];
        // After a failed write the next frame tries again.
        if let Some(n) = self.s.encode(&mut data)
            && dsn_fs_write(Self::file().as_bytes(), &data[..n]) == 0
        {
            self.kept = self.s.clone();
        }
    }
    /// Reads clock and battery, and ends a countdown that is over.
    fn look(&mut self) {
        let mut t = [0; 8];
        self.clock = (dsn_clock(&mut t) >= 0)
            .then(|| (u32::from(t[4]) * 60 + u32::from(t[5]), [t[3], t[2], t[7]]));
        self.today = store::today();
        self.battery = dsn_battery();
        self.s.timer.advance(dsn_time());
        if self.mode == Mode::Timer {
            self.s.timer.rang = false;
        }
    }
    fn minutes(&self) -> u32 {
        self.s.timer.minutes(dsn_time())
    }
    fn time(&self) -> String {
        self.clock
            .map_or("--:--".into(), |(minute, _)| hhmm(minute))
    }
    /// Unfinished tasks for today, as positions in the list.
    fn due(&self) -> impl Iterator<Item = usize> + '_ {
        let open = |t: &model::Task| {
            !t.done && !t.deleted && !self.today.is_empty() && t.due == self.today
        };
        self.tasks
            .tasks
            .iter()
            .enumerate()
            .filter(move |(_, t)| open(t))
            .map(|(i, _)| i)
    }
    fn current(&self) -> Option<Item> {
        let items = self.s.items();
        items.get(self.slide % items.len().max(1)).copied()
    }

    /// Whether the screen changed.
    fn event(&mut self, event: u32) -> bool {
        let (x, y) = (ev_x(event), ev_y(event));
        match ev_type(event) {
            // The firmware keeps long presses in this corner to itself, and uses them to send a
            // home screen what Dessen has no event for: x=0 is a tick, x=1..4 a swipe with the
            // height it began at, x=5 the edge swipe for Back (DessenAppActivity.cpp).
            DSN_EV_LONG_PRESS if x == 0 && y == 0 => self.tick(),
            DSN_EV_LONG_PRESS if x == 5 && y < 72 && self.mode != Mode::Home => self.back(),
            DSN_EV_LONG_PRESS if x == 5 && y < 72 => self.swipe(Swipe::Right, y * 800 / 72),
            DSN_EV_LONG_PRESS if (1..=4).contains(&x) && y < 72 => {
                let way = [Swipe::Up, Swipe::Down, Swipe::Left, Swipe::Right][x as usize - 1];
                self.swipe(way, y * 800 / 72)
            }
            DSN_EV_TAP | DSN_EV_LONG_PRESS => {
                let inside =
                    |r: &[i32; 4]| x >= r[0] && y >= r[1] && x < r[0] + r[2] && y < r[1] + r[3];
                match self.hits.iter().rev().find(|(r, _)| inside(r)) {
                    Some(&(_, msg)) => self.update(msg),
                    None => false,
                }
            }
            DSN_EV_SWIPE_UP => self.swipe(Swipe::Up, 304),
            DSN_EV_SWIPE_DOWN => self.swipe(Swipe::Down, 304),
            DSN_EV_SWIPE_LEFT | DSN_EV_NEXT => self.swipe(Swipe::Left, 304),
            DSN_EV_SWIPE_RIGHT | DSN_EV_PREV => self.swipe(Swipe::Right, 304),
            DSN_EV_BACK => self.back(),
            _ => false,
        }
    }
    /// Repaints only when something on the panel is out of date.
    fn tick(&mut self) -> bool {
        self.look();
        let now = (self.clock, self.minutes(), self.s.timer.running());
        match self.mode {
            Mode::Home | Mode::Panel => now != self.shown,
            Mode::Timer => (now.1, now.2) != (self.shown.1, self.shown.2),
            _ => false,
        }
    }
    fn back(&mut self) -> bool {
        match self.mode {
            Mode::Home => return false,
            Mode::Story(_) => self.mode = Mode::Paper,
            Mode::Chat(_) => self.mode = Mode::Messages,
            _ => self.mode = Mode::Home,
        }
        self.note = "";
        self.look();
        true
    }
    fn swipe(&mut self, way: Swipe, from: i32) -> bool {
        let step = if matches!(way, Swipe::Left) { 1 } else { -1 };
        match (self.mode, way) {
            (Mode::Home, Swipe::Down) => self.update(Msg::Go(Mode::Panel)),
            (Mode::Home, Swipe::Up) => (195..495).contains(&from) && self.remove(),
            (Mode::Home, _) if from > 665 => self.update(Msg::Dock(self.dock as i32 + step)),
            (Mode::Home, _) if from < 135 => self.update(Msg::Notice(step)),
            (Mode::Home, _) => self.update(Msg::Slide(step)),
            (Mode::Panel, Swipe::Up) => self.back(),
            (Mode::Story(_), Swipe::Left | Swipe::Right) => self.update(Msg::Turn(step)),
            (Mode::Panel, _) => false,
            (_, Swipe::Right) => self.back(),
            _ => false,
        }
    }
    fn remove(&mut self) -> bool {
        let before = (self.s.saved.clone(), self.s.dismissed);
        let removed = self.current().is_some_and(|item| self.s.remove(item));
        if removed {
            self.undo = Some(before);
            self.note = "";
        }
        removed
    }
    fn complete(&mut self, i: usize) -> Result<(), &'static str> {
        if self.readonly {
            return Err("Open Tasks to check the list");
        }
        let mut next = self.tasks.clone();
        next.tasks[i].toggle();
        store::commit(&mut next)?;
        self.tasks = next;
        Ok(())
    }
    /// Hands over to a screen that replaces this app. It only returns when that failed.
    fn leave(&mut self, open: impl Fn() -> i32, failed: &'static str) {
        self.keep();
        open();
        self.note = failed;
    }
    fn update(&mut self, msg: Msg) -> bool {
        let now = dsn_time();
        let undo = self.undo.take();
        self.note = "";
        match msg {
            Msg::Go(mode) => {
                self.mode = mode;
                match mode {
                    Mode::Paper => self.saved_tab = false,
                    Mode::Chat(k) => self.s.unread &= !(1 << k),
                    _ => {}
                }
            }
            Msg::Notice(step) => self.notice = turn(self.notice, step, self.notices().len()),
            Msg::View => {
                self.s.view = (self.s.view + 1) % 4;
                self.slide = 0;
            }
            Msg::Slide(step) => self.slide = turn(self.slide, step, self.s.items().len()),
            Msg::Open(Item::Book(k)) => {
                self.s.book = k as u8;
                let path = book_path(k);
                if dsn_fs_read_at(path.as_bytes(), 0, &mut [0]) > 0 {
                    self.leave(|| dsn_open_book(path.as_bytes()), "Could not open the book");
                } else {
                    self.note = "Book file is missing";
                }
            }
            Msg::Open(Item::Paper) => return self.update(Msg::Go(Mode::Paper)),
            Msg::Open(Item::Article(k)) => {
                if self.mode == Mode::Home {
                    self.saved_tab = self.s.is_saved(k);
                }
                self.mode = Mode::Story(k);
            }
            Msg::Undo => {
                if let Some((saved, dismissed)) = undo {
                    self.s.saved = saved;
                    self.s.dismissed = dismissed;
                }
            }
            Msg::Complete(i) => {
                if let Err(e) = self.complete(i) {
                    self.note = e;
                }
            }
            Msg::Tasks => {
                let app = format!("{}/app.bin", folder());
                if dsn_fs_read_at(app.as_bytes(), 0, &mut [0]) > 0 {
                    self.leave(|| dsn_open_app(app.as_bytes()), "Could not open Tasks");
                } else {
                    self.note = "Tasks app is not installed";
                }
            }
            Msg::Dock(page) => {
                let page = page.clamp(0, 2) as usize;
                if page == self.dock {
                    self.undo = undo; // still on the panel
                    return false;
                }
                self.dock = page;
            }
            Msg::Library => {
                self.leave(|| dsn_open_home(DSN_HOME_LIBRARY), "Could not open Reading")
            }
            Msg::Transfer => self.leave(
                || dsn_open_home(DSN_HOME_TRANSFER),
                "Could not open Transfer",
            ),
            Msg::Settings => self.leave(
                || dsn_open_home(DSN_HOME_SETTINGS),
                "Could not open Settings",
            ),
            Msg::Load(minutes) => self.s.timer.load(minutes),
            Msg::Pomodoro(on) => self.s.timer.mode(on),
            Msg::Start => {
                self.s.timer.toggle(now);
                self.notice = 0;
            }
            Msg::Reset => self.s.timer.reset(),
            Msg::Saved(on) => self.saved_tab = on,
            Msg::Bookmark(k) => self.s.toggle_saved(k),
            Msg::Turn(step) => {
                let Mode::Story(k) = self.mode else {
                    return false;
                };
                let page = i32::from(self.s.places[k]) + step;
                if page < 0 || page as usize >= EDITION[k].pages.len() {
                    return false;
                }
                self.s.places[k] = page as u8;
            }
            Msg::Finish(k) => {
                self.s.finished |= 1 << k;
                self.s.places[k] = 0;
                self.mode = Mode::Paper;
            }
            Msg::Reply(k) => match store::input(&format!("Message {}", PEOPLE[k].0), REPLY) {
                Ok(body) if !body.is_empty() => {
                    self.look();
                    let time = self.time();
                    self.s.send(k, body, time);
                }
                Err(e) if e != "Cancelled" => self.note = "Too long, not sent",
                // The keyboard was on the panel, so draw again either way.
                _ => {}
            },
        }
        self.look();
        true
    }
}

fn book_path(k: usize) -> String {
    format!("{}/{}", own_folder(), BOOKS[k].file)
}
/// CrossPoint's own reading position, or the mock one for a book not opened yet.
fn progress(k: usize) -> i32 {
    match dsn_book_progress(book_path(k).as_bytes()) {
        p if p > 0 => p,
        _ => BOOKS[k].start,
    }
}
fn turn(at: usize, step: i32, count: usize) -> usize {
    (at as i32 + step).rem_euclid(count.max(1) as i32) as usize
}
