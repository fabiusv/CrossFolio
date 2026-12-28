#![no_std]
#![no_main]
#![forbid(unsafe_code)]
extern crate alloc;
mod model;
mod store;
use alloc::{format, string::String};
use model::{NOTES, State, TITLE, date};
use xpui::{
    Alignment, Alignment2D, App, Canvas, Edges, Font, HStack, INFINITY, Ink, Key, Modifiers,
    NATURAL, Paint, Point, Rect, Screen, Shape, Spacer, SwipeDir, Text, VStack, View, hstack,
};
use xpui_dessen::{files, system as sys};
xpui_dessen::heap!(32768);
xpui_dessen::stack!(3072);

/// Where store.rs keeps the tasks: this app's own folder.
fn folder() -> String {
    files::config("tasks")
        .ok()
        .and_then(|path| {
            core::str::from_utf8(&path)
                .ok()?
                .rsplit_once('/')
                .map(|(dir, _)| dir.into())
        })
        .unwrap_or_default()
}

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
        held: 0,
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
    Exit,
}

struct Todo {
    state: State,
    readonly: bool,
    today: String,
    status: &'static str,
    tab: Tab,
    page: usize,
    // Keep toggled rows in their original slots until the list is rebuilt.
    held: u32,
    selected: Option<usize>,
    confirm: bool,
}
const PAGE: usize = 5;
const _: () = assert!(model::LIMIT <= u32::BITS as usize);
impl Todo {
    fn visible(&self) -> impl Iterator<Item = usize> + '_ {
        self.state
            .tasks
            .iter()
            .enumerate()
            .filter(|(i, t)| {
                let held = self.held & (1 << i) != 0;
                !t.deleted
                    && match self.tab {
                        Tab::Inbox => !t.done || held,
                        Tab::Today => {
                            (!t.done || held) && !self.today.is_empty() && t.due == self.today
                        }
                        Tab::Done => t.done || held,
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
            Msg::Toggle(i) => next.tasks[i].toggle(),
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
        store::commit(&mut next)?;
        self.state = next;
        match msg {
            Msg::Toggle(i) => self.held ^= 1 << i,
            // Adding, deleting and syncing can move indices or change page boundaries.
            Msg::Add | Msg::Delete | Msg::Sync => self.held = 0,
            _ => {}
        }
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
const ROW: i32 = 88;

fn label(text: &str, msg: Msg) -> impl View<Msg> + '_ {
    Text::new(text)
        .frame(NATURAL.height(64).max_width(INFINITY))
        .on_tap(msg)
}

/// The arrow every CrossFolio app has in its top left corner.
fn back(msg: Msg) -> impl View<Msg> {
    Canvas::new(|pen, bounds| {
        let x = bounds.x() + 27;
        let y = bounds.y() + bounds.height() / 2;
        pen.line(
            Point::new(x + 6, y - 12),
            Point::new(x - 6, y),
            3,
            Ink::Black,
        );
        pen.line(
            Point::new(x - 6, y),
            Point::new(x + 6, y + 12),
            3,
            Ink::Black,
        );
    })
    .frame(NATURAL.width(82).height(88))
    .on_tap(msg)
}

fn tab_label(name: &'static str, tab: Tab, active: Tab) -> impl View<Msg> {
    let selected = active == tab;
    let title = Text::new(name);
    let title = if selected { title.bold() } else { title };
    title
        .frame(NATURAL.height(54))
        .border_edges(Edges::BOTTOM, if selected { 3 } else { 0 })
        .frame(NATURAL.height(74).max_width(INFINITY))
        .on_tap(Msg::Tab(tab))
}

fn check(index: usize, done: bool) -> impl View<Msg> {
    Canvas::new(move |pen, bounds| {
        let x = bounds.x() + bounds.width() / 2;
        let y = bounds.y() + bounds.height() / 2;
        // Dessen fills each circle in one call. A stroked outline crosses the VM per scanline.
        pen.fill(Rect::new(x - 17, y - 17, 34, 34), Shape::Circle, Ink::Black);
        pen.fill(Rect::new(x - 15, y - 15, 30, 30), Shape::Circle, Ink::White);
        if done {
            pen.line(
                Point::new(x - 9, y),
                Point::new(x - 3, y + 6),
                3,
                Ink::Black,
            );
            pen.line(
                Point::new(x - 3, y + 6),
                Point::new(x + 10, y - 7),
                3,
                Ink::Black,
            );
        }
    })
    .frame(NATURAL.width(76).height(ROW))
    .on_tap(Msg::Toggle(index))
}

impl Todo {
    fn row(&self, index: usize) -> impl View<Msg> + '_ {
        let task = &self.state.tasks[index];
        let due = if task.due.is_empty() {
            ""
        } else if task.due == self.today {
            "Due today"
        } else {
            task.due.as_str()
        };
        let has_info = !due.is_empty() || !task.notes.is_empty();
        let title = Text::new(task.title.as_str()).line_limit(if has_info { 1 } else { 2 });
        let mut lines = VStack::new(1).push(title);
        if has_info {
            let mut info = HStack::new(14);
            if !due.is_empty() {
                info = info.push(Text::new(due).font(Font::ui_small()).bold());
            }
            if !task.notes.is_empty() {
                info = info.push(
                    Text::new(task.notes.as_str())
                        .font(Font::ui_small())
                        .flexible(),
                );
            }
            lines = lines.push(info);
        }
        let title = lines
            .frame(
                NATURAL
                    .height(ROW)
                    .max_width(INFINITY)
                    .alignment(Alignment2D::LEADING),
            )
            .on_tap(Msg::Open(index))
            .flexible();
        hstack![0; check(index, task.done), title]
    }

    fn inbox(&self) -> VStack<'_, Msg> {
        let plus = Canvas::new(|pen, bounds| {
            let x = bounds.x() + bounds.width() / 2;
            let y = bounds.y() + bounds.height() / 2;
            pen.line(Point::new(x - 16, y), Point::new(x + 16, y), 3, Ink::Black);
            pen.line(Point::new(x, y - 16), Point::new(x, y + 16), 3, Ink::Black);
        })
        .frame(NATURAL.width(82).height(88))
        .on_tap(Msg::Add);
        let title = Text::new("Tasks").font(Font::title()).bold();
        let mut col = VStack::new(0)
            .push(
                hstack![0; back(Msg::Exit), Spacer::new(), title, Spacer::new(), plus]
                    .align(Alignment::Center),
            )
            .push(hstack![0;
                tab_label("Inbox",Tab::Inbox,self.tab).flexible(),
                tab_label("Today",Tab::Today,self.tab).flexible(),
                tab_label("Done",Tab::Done,self.tab).flexible()
            ]);
        let count = self.visible().count();
        if count == 0 {
            let hint = if self.tab == Tab::Today && self.today.is_empty() {
                "Set clock to use Today"
            } else {
                match self.tab {
                    Tab::Done => "No completed tasks",
                    Tab::Today => "Nothing due today",
                    Tab::Inbox => "Tap + to add a task",
                }
            };
            col = col.push(Text::new(hint).frame(NATURAL.height(160).max_width(INFINITY)));
        }
        for i in self.visible().skip(self.page * PAGE).take(PAGE) {
            col = col.push(self.row(i));
        }
        col = col.push(Spacer::new());
        if count > PAGE {
            let pages = count.div_ceil(PAGE);
            let page = Text::new(format!("{} / {}", self.page + 1, pages)).font(Font::ui_small());
            col = col.push(hstack![0;
                label(if self.page > 0 { "Prev" } else { "" },Msg::Page(false)).flexible(),
                page, label(if self.page+1 < pages { "Next" } else { "" },Msg::Page(true)).flexible()
            ].align(Alignment::Center));
        }
        let status = if self.status.is_empty() {
            format!("{} pending", self.state.pending())
        } else {
            self.status.into()
        };
        col.push(hstack![0;
            Text::new(status).font(Font::ui_small()).padding_edges(Edges::LEADING, 16),
            Spacer::new(),
            Text::new("Mock sync").font(Font::ui_small()).frame(NATURAL.width(144).height(64)).on_tap(Msg::Sync)
        ].align(Alignment::Center))
    }

    fn detail(&self, i: usize) -> VStack<'_, Msg> {
        let task = &self.state.tasks[i];
        let note = if task.notes.is_empty() {
            "No note"
        } else {
            &task.notes
        };
        let due = if task.due.is_empty() {
            "No due date"
        } else {
            &task.due
        };
        let mut col = VStack::new(12)
            .push(
                hstack![8;
                    back(Msg::Close),
                    Spacer::new(), Text::new(self.status).font(Font::ui_small())
                ]
                .align(Alignment::Center),
            )
            .push(
                Text::new(task.title.as_str())
                    .font(Font::title())
                    .line_limit(3)
                    .shrink_to_fit(),
            );
        if self.confirm {
            return col.push(Text::new("Delete this task?").bold())
                .push(hstack![8; label("Cancel",Msg::Cancel).flexible(),label("Delete",Msg::Delete).flexible()]);
        }
        col = col.push(Text::new(note).line_limit(4))
            .push(hstack![8; label("Rename",Msg::Title).flexible(),label("Edit note",Msg::Notes).flexible()])
            .push(Text::new(due).bold())
            .push(hstack![8;label("Today",Msg::Today).flexible(),label("Date",Msg::Date).flexible(),label("Clear",Msg::Clear).flexible()]);
        let toggle = if task.done { "Reopen" } else { "Complete" };
        col.push(Spacer::new()).push(hstack![8;
            label("Delete",Msg::Delete).flexible(),
            Text::new(toggle).bold().frame(NATURAL.height(66).max_width(INFINITY))
                .background(Shape::Rounded(10), Paint::Stroke(2,Ink::Black)).on_tap(Msg::Toggle(i)).flexible()
        ])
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
            SwipeDir::Right if self.page == 0 => Some(Msg::Exit),
            SwipeDir::Left => Some(Msg::Page(true)),
            SwipeDir::Right => Some(Msg::Page(false)),
            _ => None,
        }
    }
    fn body(&self) -> impl View<Msg> {
        let content = match self.selected {
            Some(i) => self.detail(i),
            None => self.inbox(),
        };
        content.padding(20)
    }
    fn update(&mut self, msg: Msg) {
        self.status = "";
        match msg {
            Msg::Tab(t) => {
                self.tab = t;
                self.held = 0;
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
            Msg::Exit => xpui::dismiss(),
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
