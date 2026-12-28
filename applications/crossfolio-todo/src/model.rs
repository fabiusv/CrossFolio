use alloc::{string::String, vec::Vec};
use serde::{Deserialize, Serialize};

pub const CAP: usize = 8192;
pub const LIMIT: usize = 24;
pub const TITLE: usize = 72;
pub const NOTES: usize = 120;
#[derive(Clone, Deserialize, Serialize)]
pub struct Task {
    pub id: u32,
    pub title: String,
    pub notes: String,
    pub due: String,
    #[serde(default)]
    pub done: bool,
    #[serde(default)]
    pub pending: bool,
    #[serde(default)]
    pub deleted: bool,
}

#[derive(Clone, Deserialize, Serialize)]
pub struct State {
    pub revision: u32,
    pub next: u32,
    pub tasks: Vec<Task>,
}

pub fn date(s: &str) -> bool {
    let b = s.as_bytes();
    if b.len() != 10 || b[4] != b'-' || b[7] != b'-' || !s.is_ascii() {
        return false;
    }
    let (Ok(y), Ok(m), Ok(d)) = (
        s[..4].parse::<u16>(),
        s[5..7].parse::<u8>(),
        s[8..].parse::<u8>(),
    ) else {
        return false;
    };
    let max = match m {
        1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
        4 | 6 | 9 | 11 => 30,
        2 => {
            if y % 4 == 0 && (y % 100 != 0 || y % 400 == 0) {
                29
            } else {
                28
            }
        }
        _ => 0,
    };
    y >= 1970 && d > 0 && d <= max && b.iter().all(|c| c.is_ascii_digit() || *c == b'-')
}

fn checksum(bytes: &[u8]) -> u32 {
    bytes.iter().fold(2166136261, |a, b| {
        (a ^ u32::from(*b)).wrapping_mul(16777619)
    })
}
impl Task {
    pub fn toggle(&mut self) {
        self.done = !self.done;
        self.pending = true;
    }
}
impl State {
    fn parse(data: &[u8]) -> Option<Self> {
        let (s, _) = serde_json_core::from_slice_escaped::<Self>(data, &mut [0; NOTES]).ok()?;
        if s.tasks.len() > LIMIT || s.next == 0 || s.revision == 0 {
            return None;
        }
        for (i, t) in s.tasks.iter().enumerate() {
            if t.title.trim().is_empty()
                || t.title.len() > TITLE
                || t.notes.len() > NOTES
                || t.id == 0
                || t.id >= s.next
                || (!t.due.is_empty() && t.due != "today" && !date(&t.due))
                || s.tasks[..i].iter().any(|a| a.id == t.id)
            {
                return None;
            }
        }
        Some(s)
    }
    pub fn fixture(today: &str) -> Self {
        let mut s = Self::parse(include_bytes!("../fixtures/tasks.json")).expect("checked fixture");
        for t in &mut s.tasks {
            if t.due == "today" {
                t.due = today.into()
            }
        }
        s
    }
    pub fn add(&mut self, title: String, due: String) -> Result<(), &'static str> {
        if self.tasks.len() >= LIMIT {
            return Err("Full: delete + sync");
        }
        if title.trim().is_empty() || title.len() > TITLE {
            return Err("Check title");
        }
        let id = self.next;
        self.next = id.checked_add(1).ok_or("ID limit")?;
        self.tasks.insert(
            0,
            Task {
                id,
                title,
                notes: String::new(),
                due,
                done: false,
                pending: true,
                deleted: false,
            },
        );
        Ok(())
    }
    pub fn pending(&self) -> usize {
        self.tasks.iter().filter(|t| t.pending).count()
    }
    // Send only the latest state of each ID. Fail before clearing any
    // pending flags so a retry can safely repeat the same idempotent writes.
    pub fn sync(&mut self, api: &mut impl TaskApi) -> Result<(), &'static str> {
        for task in self.tasks.iter().filter(|task| task.pending) {
            api.put(task)?;
        }
        self.tasks.retain(|t| !t.deleted);
        for t in &mut self.tasks {
            t.pending = false
        }
        Ok(())
    }
    pub fn encode(&self, out: &mut [u8]) -> Option<usize> {
        if out.len() < 8 {
            return None;
        }
        out[..4].copy_from_slice(b"CF01");
        let n = serde_json_core::to_slice(self, &mut out[8..]).ok()?;
        let hash = checksum(&out[8..8 + n]);
        out[4..8].copy_from_slice(&hash.to_le_bytes());
        Some(n + 8)
    }
    pub fn decode(data: &[u8]) -> Option<Self> {
        if data.len() < 8
            || data.len() > CAP
            || &data[..4] != b"CF01"
            || checksum(&data[8..]).to_le_bytes() != data[4..8]
        {
            return None;
        }
        Self::parse(&data[8..])
    }
}

/// Local stand-in for PUT /v1/tasks/{id}. Deleted tasks are tombstones.
pub trait TaskApi {
    fn put(&mut self, task: &Task) -> Result<(), &'static str>;
}

pub struct MockApi {
    pub online: bool,
}

impl TaskApi for MockApi {
    fn put(&mut self, _task: &Task) -> Result<(), &'static str> {
        if self.online {
            Ok(())
        } else {
            Err("Offline. Changes kept.")
        }
    }
}
