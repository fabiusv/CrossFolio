#![no_std]
#![no_main]
#![forbid(unsafe_code)]
extern crate alloc;
mod model;
mod store;
use alloc::{format, string::String};
use model::{NOTES, State, TITLE, date};
use xpui::{
    App, Button, ButtonStyle, Canvas, Divider, Ink, Key, Modifiers, NATURAL, NavigationScreen,
    Point, Rect, Screen, Shape, Spacer, SwipeDir, Text, VStack, View, hstack,
};
xpui_dessen::heap!(32768);
xpui_dessen::stack!(3072);

fn app() -> App {
    let today = store::today();
    let (state, status, readonly) = store::load(&today);
    App::new(Todo {
        state,
        readonly,
        today,
        status,
        tab: Tab::Inbox,
        page: 0,
        selected: None,
        confirm: false,
    })
}

xpui_dessen::main!(app);

#[derive(Clone, Copy, PartialEq)]
enum Tab {
    Inbox,
    Today,
    Done,
}
#[derive(Clone, Copy)]
enum Msg {
    Tab(Tab),
    Add,
    Toggle(usize),
    Open(usize),
    Close,
    Title,
    Notes,
    Date,
    Today,
    Clear,
    Delete,
    Cancel,
    Page(bool),
    Sync,
}

struct Todo {
    state: State,
    readonly: bool,
    today: String,
    status: &'static str,
    tab: Tab,
    page: usize,
    selected: Option<usize>,
    confirm: bool,
}
const PAGE: usize = 4;
impl Todo {
    fn visible(&self) -> impl Iterator<Item = usize> + '_ {
        self.state
            .tasks
            .iter()
            .enumerate()
            .filter(|(_, t)| {
                !t.deleted
                    && match self.tab {
                        Tab::Inbox => !t.done,
                        Tab::Today => !t.done && !self.today.is_empty() && t.due == self.today,
                        Tab::Done => t.done,
                    }
            })
            .map(|(i, _)| i)
    }
    fn clamp(&mut self) {
        self.page = self
            .page
            .min(self.visible().count().saturating_sub(1) / PAGE);
    }
    fn edit(&mut self, msg: Msg) -> Result<(), &'static str> {
        if self.readonly {
            return Err("Read only");
        }
        let mut next = self.state.clone();
        match msg {
            Msg::Add => {
                let title = store::input("Task title", TITLE)?;
                let due = if self.tab == Tab::Today {
                    self.today.clone()
                } else {
                    String::new()
                };
                next.add(title, due)?;
            }
            Msg::Sync => next.sync(&mut model::MockApi { online: true })?,
            Msg::Toggle(i) => {
                let t = &mut next.tasks[i];
                t.done = !t.done;
                t.pending = true
            }
            _ => {
                let Some(index) = self.selected else {
                    return Ok(());
                };
                let t = &mut next.tasks[index];
                match msg {
                    Msg::Title => {
                        let title = store::input("New title", TITLE)?;
                        if title.is_empty() {
                            return Err("Title required");
                        }
                        t.title = title;
                    }
                    Msg::Notes => t.notes = store::input("Replace note", NOTES)?,
                    Msg::Date => {
                        let due = store::input("YYYY-MM-DD", 10)?;
                        if !date(&due) {
                            return Err("Use YYYY-MM-DD");
                        }
                        t.due = due;
                    }
                    Msg::Today => {
                        if self.today.is_empty() {
                            return Err("Set device clock");
                        }
                        t.due = self.today.clone();
                    }
                    Msg::Clear => t.due.clear(),
                    Msg::Delete => t.deleted = true,
                    _ => return Ok(()),
                }
                t.pending = true;
            }
        }
        next.revision = next.revision.checked_add(1).ok_or("Revision limit")?;
        store::save(&next)?;
        self.state = next;
        if matches!(msg, Msg::Add) {
            self.page = 0;
            if self.tab == Tab::Done || self.today.is_empty() {
                self.tab = Tab::Inbox
            }
        }
        if matches!(msg, Msg::Toggle(_) | Msg::Delete) {
            self.selected = None;
            self.confirm = false
        }
        self.clamp();
        self.status = if matches!(msg, Msg::Sync) {
            "Mock synced"
        } else {
            "Saved locally"
        };
        Ok(())
    }
}
impl Screen for Todo {
    type Message = Msg;
    fn title(&self) -> Option<&'static str> {
        Some(if self.selected.is_some() {
            "Task"
        } else {
            "Todo"
        })
    }
    fn on_key(&self, k: Key) -> Option<Msg> {
        match k {
            Key::Back if self.confirm => Some(Msg::Cancel),
            Key::Back if self.selected.is_some() => Some(Msg::Close),
            Key::PageForward | Key::NavNext if self.selected.is_none() => Some(Msg::Page(true)),
            Key::PageBack | Key::NavPrevious if self.selected.is_none() => Some(Msg::Page(false)),
            _ => None,
        }
    }
    fn on_swipe(&self, d: SwipeDir) -> Option<Msg> {
        match d {
            SwipeDir::Right if self.selected.is_some() => Some(Msg::Close),
            SwipeDir::Left => Some(Msg::Page(true)),
            SwipeDir::Right => Some(Msg::Page(false)),
            _ => None,
        }
    }
    fn body(&self) -> impl View<Msg> {
        let plain = ButtonStyle::Plain;
        let primary = ButtonStyle::Prominent;
        let mut col = VStack::new(15);
        if let Some(i) = self.selected {
            let t = &self.state.tasks[i];
            col = col.push(Text::new(t.title.as_str()).line_limit(3));
            if self.confirm {
                let cancel = Button::new("Cancel", Msg::Cancel);
                let remove = Button::new("Delete", Msg::Delete).style(primary);
                col = col
                    .push(Text::new("Delete this task?"))
                    .push(hstack![10; cancel, remove]);
            } else {
                let note = if t.notes.is_empty() {
                    "No note"
                } else {
                    t.notes.as_str()
                };
                let due = if t.due.is_empty() {
                    "No due date"
                } else {
                    t.due.as_str()
                };
                let edit = hstack![10;
                    Button::new("Rename", Msg::Title),
                    Button::new("Edit note", Msg::Notes)
                ];
                let dates = hstack![8;
                    Button::new("Today", Msg::Today),
                    Button::new("Date", Msg::Date),
                    Button::new("Clear", Msg::Clear)
                ];
                let toggle =
                    Button::new(if t.done { "Reopen" } else { "Complete" }, Msg::Toggle(i));
                let actions = hstack![8;
                    Button::new("Back", Msg::Close),
                    Button::new("Delete", Msg::Delete).style(plain)
                ];
                col = col
                    .push(Text::new(note).line_limit(4))
                    .push(edit)
                    .push(Text::new(due))
                    .push(dates)
                    .push(toggle.style(primary))
                    .push(actions);
            }
        } else {
            let tab = |label: &'static str, t: Tab| {
                Button::new(label, Msg::Tab(t)).style(if t == self.tab {
                    ButtonStyle::Bordered
                } else {
                    plain
                })
            };
            col = col.push(
                hstack![4;tab("Inbox",Tab::Inbox),tab("Today",Tab::Today),tab("Done",Tab::Done)],
            );
            col = col.push(Divider::new());
            let n = self.visible().count();
            if n == 0 {
                col = col.push(Text::new(
                    if self.tab == Tab::Today && self.today.is_empty() {
                        "Set clock to use Today"
                    } else {
                        "No tasks here"
                    },
                ))
            }
            for i in self.visible().skip(self.page * PAGE).take(PAGE) {
                let t = &self.state.tasks[i];
                let done = t.done;
                let tick = Canvas::new(move |pen, bounds| {
                    let x = bounds.x() + 10;
                    let y = bounds.y() + 10;
                    pen.stroke(Rect::new(x, y, 28, 28), Shape::Rounded(4), 2, Ink::Black);
                    if done {
                        pen.line(
                            Point::new(x + 6, y + 14),
                            Point::new(x + 12, y + 20),
                            3,
                            Ink::Black,
                        );
                        pen.line(
                            Point::new(x + 12, y + 20),
                            Point::new(x + 23, y + 7),
                            3,
                            Ink::Black,
                        );
                    }
                })
                .frame(NATURAL.width(48).height(48))
                .on_tap(Msg::Toggle(i));
                let title = Text::new(t.title.as_str()).line_limit(2);
                let title = Button::label(title, Msg::Open(i)).style(plain);
                col = col.push(hstack![4; tick, title]).push(Divider::new());
            }
            if n > PAGE {
                let position = Text::new(format!("{} / {}", self.page + 1, n.div_ceil(PAGE)));
                col = col.push(hstack![8;
                    Button::new("Prev", Msg::Page(false)).style(plain),
                    Spacer::new(), position, Spacer::new(),
                    Button::new("Next", Msg::Page(true)).style(plain)
                ]);
            }
            col = col.push(Spacer::new()).push(hstack![8;
                Button::new("+ Add task",Msg::Add).style(primary),
                Spacer::new(), Button::new("Mock sync",Msg::Sync).style(plain)
            ]);
        }
        let status = if self.status.is_empty() {
            format!("{} pending", self.state.pending())
        } else {
            self.status.into()
        };
        NavigationScreen::new(col).detail(status)
    }
    fn update(&mut self, msg: Msg) {
        self.status = "";
        match msg {
            Msg::Tab(t) => {
                self.tab = t;
                self.page = 0;
            }
            Msg::Page(_) if self.selected.is_some() => {}
            Msg::Page(fwd) => {
                self.page = if fwd {
                    self.page + 1
                } else {
                    self.page.saturating_sub(1)
                };
                self.clamp();
            }
            Msg::Open(i) => self.selected = Some(i),
            Msg::Close => {
                self.selected = None;
                self.confirm = false;
            }
            Msg::Delete if !self.confirm => self.confirm = true,
            Msg::Cancel => self.confirm = false,
            other => {
                if let Err(e) = self.edit(other) {
                    self.status = e
                }
            }
        }
    }
}
