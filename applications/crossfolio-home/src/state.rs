//! State and mock data. Plain logic, tested on the computer.
use alloc::{format, string::String, vec, vec::Vec};
use serde::{Deserialize, Serialize};

/// Largest state file.
pub const FILE: usize = 12288;
/// Longest reply, in bytes. Eight messages a chat then always fit FILE.
pub const REPLY: usize = 200;
const CHAT: usize = 8;

pub struct Book {
    pub title: &'static str,
    pub author: &'static str,
    pub start: i32,
    pub file: &'static str,
}
pub const BOOKS: [Book; 3] = [
    Book {
        title: "The Glass Orchard",
        author: "E. Linden",
        start: 42,
        file: "glass-orchard.epub",
    },
    Book {
        title: "Night Atlas",
        author: "J. Keller",
        start: 18,
        file: "night-atlas.epub",
    },
    Book {
        title: "Sea Salt",
        author: "Alma West",
        start: 0,
        file: "sea-salt.epub",
    },
];

pub struct Article {
    pub section: &'static str,
    pub title: &'static str,
    pub brief: &'static str,
    pub pages: &'static [&'static str],
}
/// The first three are today's paper, the others were saved earlier.
pub const TODAY: usize = 3;
pub const EDITION: [Article; 5] = [
    Article {
        section: "Coast",
        title: "Gull Point shines again",
        brief: "After eight dark years, the lighthouse is back in service.",
        pages: &[
            "The lamp at Gull Point shone again last night. People gathered on the breakwater to watch its beam pass over the bay for the first time in eight years.",
            "A team of local glassmakers spent the winter replacing a cracked prism in the lantern room. The old keeper’s house will open to visitors on Sunday.",
            "The volunteers kept one piece of the old prism. It now sits in the kitchen window of the keeper’s house, throwing a small rainbow across the table each morning.",
        ],
    },
    Article {
        section: "City",
        title: "A library on wheels",
        brief: "The new book bus stops at the market every Friday.",
        pages: &[
            "A blue bus pulled up beside the flower stalls just before nine. By the time the market bell rang, eleven children had climbed aboard and the first stack of picture books was gone.",
            "The library will take requests at each stop and bring the books the following week. Readers can return a loan at any branch, or leave it with the driver on Friday.",
        ],
    },
    Article {
        section: "Field notes",
        title: "Following the swifts",
        brief: "A rooftop census maps the spaces where swifts nest.",
        pages: &[
            "At dusk, Mira takes a folding chair up to the roof and waits. The first swift disappears into a gap beneath a slate tile. She draws a small circle on her map.",
            "By summer’s end, the team will have a record of every occupied roof on the street. Builders can use the maps to keep those openings clear when they repair the tiles.",
        ],
    },
    Article {
        section: "Design",
        title: "The case for quiet screens",
        brief: "A page that sits still is easier to stay with.",
        pages: &[
            "A screen that waits for you asks for less. Nothing slides in, nothing blinks, and the page you left is the page you find.",
            "Designers can borrow that patience: show one thing well, and let the reader decide when it changes.",
        ],
    },
    Article {
        section: "Food",
        title: "Bread that waits overnight",
        brief: "A slow dough does most of the work while you sleep.",
        pages: &[
            "Stir flour, water, salt and a pinch of yeast until no dry patches remain. Cover the bowl and leave it on the counter.",
            "By morning the dough is full of bubbles. Fold it twice, let it rest, and bake it in a hot covered pot.",
        ],
    },
];

pub const PEOPLE: [(&str, &str, &str); 3] = [
    (
        "Lina",
        "09:28",
        "I got us a table outside. See you at half past ten!",
    ),
    ("Max", "08:12", "Would Sunday work for a walk by the lake?"),
    (
        "Mia",
        "Yesterday",
        "Thanks for lending me the book. I loved the ending.",
    ),
];

pub fn hhmm(minute: u32) -> String {
    format!("{:02}:{:02}", minute / 60 % 24, minute % 60)
}

/// Made-up timetable: four minutes to the stop, a bus at every :x6, sixteen minutes on board.
/// Gives the bus (minute of the day) and the minutes until arrival.
pub fn commute(minute: u32) -> (u32, u32) {
    let earliest = minute + 4;
    let bus = earliest + (16 - earliest % 10) % 10;
    (bus, bus - minute + 16)
}

#[derive(Clone, Serialize, Deserialize, PartialEq, Debug)]
pub struct Timer {
    pub pomodoro: bool,
    /// Eight phases: focus and break four times, the last break long.
    pub phase: u8,
    pub preset: u32,
    /// Seconds left while it stands still.
    pub left: u32,
    /// Unix time it ends at, 0 while it stands still.
    pub end: u32,
    /// Ran out and nobody has looked yet.
    pub rang: bool,
}
impl Timer {
    pub fn load(&mut self, minutes: u32) {
        self.preset = minutes.clamp(1, 180);
        self.left = self.preset * 60;
        self.end = 0;
        self.rang = false;
    }
    fn phase_minutes(&self) -> u32 {
        match self.phase {
            7 => 15,
            p if p % 2 == 1 => 5,
            _ => 25,
        }
    }
    pub fn running(&self) -> bool {
        self.end != 0
    }
    /// The clamp covers a clock that was set back.
    pub fn seconds(&self, now: u32) -> u32 {
        if self.running() {
            self.end.saturating_sub(now).min(self.preset * 60)
        } else {
            self.left
        }
    }
    pub fn minutes(&self, now: u32) -> u32 {
        self.seconds(now).div_ceil(60)
    }
    /// Ends a countdown that is over. A pomodoro loads its next phase and waits for Start.
    pub fn advance(&mut self, now: u32) {
        // A clock that was set back must not hold up the countdown.
        self.end = self.end.min(now + self.preset * 60);
        if !self.running() || now < self.end {
            return;
        }
        if self.pomodoro {
            self.phase = (self.phase + 1) % 8;
            self.load(self.phase_minutes());
        } else {
            self.end = 0;
            self.left = 0;
        }
        self.rang = true;
    }
    pub fn toggle(&mut self, now: u32) {
        if self.running() && now >= self.end {
            // It ran out before the tap on Pause.
            return self.advance(now);
        }
        if self.running() {
            self.left = self.seconds(now);
            self.end = 0;
        } else {
            if self.left == 0 {
                self.left = self.preset * 60;
            }
            self.end = now + self.left;
        }
        self.rang = false;
    }
    pub fn reset(&mut self) {
        if self.pomodoro {
            self.phase = 0;
            self.load(25);
        } else {
            self.load(self.preset);
        }
    }
    pub fn mode(&mut self, pomodoro: bool) {
        // Pause before switching, so a countdown is never lost.
        if !self.running() && self.pomodoro != pomodoro {
            self.pomodoro = pomodoro;
            self.phase = 0;
            self.load(25);
        }
    }
    pub fn name(&self) -> String {
        match self.phase {
            7 => "Long break".into(),
            p if p % 2 == 1 => "Break".into(),
            p => format!("Focus {} of 4", p / 2 + 1),
        }
    }
}

#[derive(Clone, Serialize, Deserialize, PartialEq, Debug)]
pub struct Message {
    pub mine: bool,
    pub body: String,
    pub time: String,
}

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Item {
    Book(usize),
    Paper,
    Article(usize),
}

/// What stays on the card. The firmware rebuilds the app after every book or settings visit.
#[derive(Clone, Serialize, Deserialize, PartialEq, Debug)]
pub struct State {
    pub view: u8,
    pub book: u8,
    pub timer: Timer,
    /// Reading list, in the order things were saved.
    pub saved: Vec<u8>,
    /// Today's articles that were swiped away, one bit each. The other two masks work the same way.
    pub dismissed: u8,
    pub finished: u8,
    pub unread: u8,
    pub places: Vec<u8>,
    pub chats: Vec<Vec<Message>>,
}
impl Default for State {
    fn default() -> Self {
        let mut timer = Timer {
            pomodoro: false,
            phase: 0,
            preset: 0,
            left: 0,
            end: 0,
            rang: false,
        };
        timer.load(25);
        State {
            view: 0,
            book: 0,
            timer,
            saved: vec![3, 4],
            dismissed: 0,
            finished: 0,
            unread: 1,
            places: vec![0; EDITION.len()],
            chats: PEOPLE
                .iter()
                .map(|(_, time, body)| {
                    vec![Message {
                        mine: false,
                        body: (*body).into(),
                        time: (*time).into(),
                    }]
                })
                .collect(),
        }
    }
}
impl State {
    pub fn items(&self) -> Vec<Item> {
        let list = self.saved.iter().map(|&k| Item::Article(k as usize));
        match self.view {
            0 => [Item::Book(self.book as usize), Item::Paper]
                .into_iter()
                .chain(list)
                .collect(),
            1 => (0..TODAY)
                .filter(|k| (self.dismissed | self.finished) & (1 << k) == 0)
                .map(Item::Article)
                .collect(),
            2 => (0..BOOKS.len()).map(Item::Book).collect(),
            _ => list.collect(),
        }
    }
    pub fn unread_articles(&self) -> usize {
        (0..TODAY).filter(|k| self.finished & (1 << k) == 0).count()
    }
    pub fn is_saved(&self, k: usize) -> bool {
        self.saved.contains(&(k as u8))
    }
    pub fn toggle_saved(&mut self, k: usize) {
        if self.is_saved(k) {
            self.saved.retain(|&s| s as usize != k);
        } else {
            self.saved.push(k as u8);
        }
    }
    /// Only articles leave the carousel. One from the reading list leaves that list.
    pub fn remove(&mut self, item: Item) -> bool {
        let Item::Article(k) = item else { return false };
        if self.is_saved(k) {
            self.toggle_saved(k);
            // Otherwise a saved article of today stays in the Articles view after the swipe.
            if self.view != 1 {
                return true;
            }
        }
        if k < TODAY {
            self.dismissed |= 1 << k;
        }
        true
    }
    pub fn send(&mut self, person: usize, body: String, time: String) {
        let chat = &mut self.chats[person];
        chat.push(Message {
            mine: true,
            body,
            time,
        });
        if chat.len() > CHAT {
            chat.remove(0);
        }
    }
    pub fn encode(&self, out: &mut [u8]) -> Option<usize> {
        serde_json_core::to_slice(self, out).ok()
    }
    /// Nothing for a damaged file, or one whose numbers would point outside the mock data.
    pub fn decode(data: &[u8]) -> Option<Self> {
        let mut unescape = [0; REPLY + 1];
        let (s, _): (State, _) = serde_json_core::from_slice_escaped(data, &mut unescape).ok()?;
        let sane = s.view < 4
            && (s.book as usize) < BOOKS.len()
            && s.timer.phase < 8
            && (1..=180).contains(&s.timer.preset)
            && s.timer.left <= s.timer.preset * 60
            && s.saved.iter().all(|&k| (k as usize) < EDITION.len())
            && s.places.len() == EDITION.len()
            && s.places
                .iter()
                .zip(&EDITION)
                .all(|(&p, a)| (p as usize) < a.pages.len())
            && s.chats.len() == PEOPLE.len();
        sane.then_some(s)
    }
}
