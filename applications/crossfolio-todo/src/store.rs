// Also compiled into crossfolio-home, which completes tasks from the dashboard.
use crate::{
    folder,
    model::{CAP, State, date},
    sys::{dsn_clock, dsn_fs_list, dsn_fs_read, dsn_fs_write, dsn_text_input},
};
use alloc::{format, string::String, vec};
const SLOTS: [&str; 2] = ["tasks-a.dat", "tasks-b.dat"];
pub fn today() -> String {
    let mut b = [0; 8];
    if dsn_clock(&mut b) < 0 {
        return String::new();
    }
    let s = format!(
        "{:04}-{:02}-{:02}",
        u16::from_le_bytes([b[0], b[1]]),
        b[2],
        b[3]
    );
    if date(&s) { s } else { String::new() }
}
pub fn input(prompt: &str, limit: usize) -> Result<String, &'static str> {
    let mut buf = [0; 201];
    let n = dsn_text_input(prompt.as_bytes(), &mut buf[..limit + 1]);
    if n == -1 {
        return Err("Cancelled");
    }
    let text = buf
        .get(..n as usize)
        .and_then(|b| core::str::from_utf8(b).ok())
        .ok_or("Input too long")?;
    Ok(text.trim().into())
}
// Missing and unreadable files both report IO. Refuse to replace a listed
// snapshot when it cannot be read. A torn but readable slot is recoverable.
pub fn load(today: &str) -> (State, &'static str, bool) {
    let mut best: Option<State> = None;
    let mut data = vec![0; CAP];
    let mut damaged = false;
    let mut readonly = false;
    let dir = folder();
    let list = dsn_fs_list(dir.as_bytes(), &mut data);
    let exists = SLOTS.map(|name| {
        list > 0
            && data[..list as usize]
                .split(|b| *b == b'\n')
                .any(|entry| entry == name.as_bytes())
    });
    if list < 0 {
        readonly = true
    }
    for (i, name) in SLOTS.into_iter().enumerate() {
        let n = dsn_fs_read(format!("{dir}/{name}").as_bytes(), &mut data);
        if n < 0 {
            readonly |= exists[i];
            continue;
        }
        if let Some(s) = State::decode(&data[..n as usize]) {
            if best.as_ref().is_none_or(|old| s.revision > old.revision) {
                best = Some(s)
            }
        } else {
            damaged = true
        }
    }
    match best {
        Some(s) => (
            s,
            if readonly {
                "Read only"
            } else if damaged {
                "Recovered"
            } else {
                ""
            },
            readonly,
        ),
        None if damaged || exists.contains(&true) => (
            State {
                revision: 1,
                next: 1,
                tasks: vec![],
            },
            "Check SD card",
            true,
        ),
        None => (State::fixture(today), "Demo tasks", readonly),
    }
}
/// Saves a changed copy as the next revision.
pub fn commit(next: &mut State) -> Result<(), &'static str> {
    next.revision = next.revision.checked_add(1).ok_or("Revision limit")?;
    save(next)
}
fn save(s: &State) -> Result<(), &'static str> {
    let mut data = vec![0; CAP];
    let n = s.encode(&mut data).ok_or("Storage limit")?;
    let path = format!("{}/{}", folder(), SLOTS[(s.revision % 2) as usize]);
    if dsn_fs_write(path.as_bytes(), &data[..n]) != 0 {
        return Err("Save failed");
    }
    Ok(())
}
