extern crate alloc;
#[path = "../../../src/state.rs"]
pub mod state;
#[cfg(test)]
mod tests {
    use super::state::*;

    #[test]
    fn commute_matches_the_study() {
        assert_eq!(commute(9 * 60 + 41), (9 * 60 + 46, 21));
        assert_eq!(commute(9 * 60 + 42), (9 * 60 + 46, 20));
        assert_eq!(commute(9 * 60 + 43), (9 * 60 + 56, 29));
        assert_eq!(hhmm(commute(23 * 60 + 59).0), "00:06");
    }

    #[test]
    fn timer_counts_pauses_and_ends() {
        let mut t = State::default().timer;
        t.load(1);
        t.toggle(1000);
        assert_eq!((t.minutes(1000), t.seconds(1030)), (1, 30));
        t.toggle(1030);
        assert_eq!((t.running(), t.left), (false, 30));
        t.toggle(5000);
        t.advance(5029);
        assert!(t.running());
        t.advance(5030);
        assert!(!t.running() && t.rang && t.minutes(5030) == 0);
        t.toggle(6000);
        assert_eq!(t.seconds(6000), 60);
        // A clock set back must not add time.
        assert_eq!(t.seconds(10), 60);
    }

    #[test]
    fn pomodoro_waits_between_phases() {
        let mut t = State::default().timer;
        t.mode(true);
        let mut seen = vec![];
        let mut now = 1000;
        for _ in 0..8 {
            seen.push(t.preset);
            t.toggle(now);
            now = t.end;
            t.mode(false);
            t.advance(now);
            assert!(t.pomodoro && !t.running());
        }
        assert_eq!(seen, [25, 5, 25, 5, 25, 5, 25, 15]);
        assert_eq!(t.phase, 0);
    }

    #[test]
    fn late_pause_and_a_clock_set_back() {
        let mut t = State::default().timer;
        t.mode(true);
        t.toggle(5000);
        t.toggle(5000 + 25 * 60 + 2);
        assert!(!t.running() && t.rang);
        assert_eq!((t.phase, t.left), (1, 5 * 60));

        t.toggle(9000);
        t.advance(10);
        assert_eq!(t.minutes(10), 5);
        t.advance(10 + 5 * 60);
        assert!(!t.running() && t.rang);
        t.advance(0);
        assert!(!t.running());
    }

    #[test]
    fn swiping_removes_only_articles() {
        let mut s = State::default();
        assert_eq!(
            s.items(),
            [
                Item::Book(0),
                Item::Paper,
                Item::Article(3),
                Item::Article(4)
            ]
        );
        assert!(!s.remove(Item::Book(0)) && !s.remove(Item::Paper));
        assert!(s.remove(Item::Article(3)));
        assert_eq!(s.items().len(), 3);
        s.view = 1;
        s.toggle_saved(0);
        s.remove(Item::Article(0));
        assert_eq!(s.items(), [Item::Article(1), Item::Article(2)]);
        assert!(!s.is_saved(0));
        // Dismissing is not reading.
        assert_eq!(s.unread_articles(), 3);
    }

    #[test]
    fn a_full_state_survives_a_restart() {
        let mut s = State::default();
        for k in 0..EDITION.len() {
            if !s.is_saved(k) {
                s.toggle_saved(k);
            }
        }
        for person in 0..PEOPLE.len() {
            for _ in 0..12 {
                // Quotes double in JSON: the largest a reply can get.
                s.send(person, "\"".repeat(REPLY), "23:59".into());
            }
            assert_eq!(s.chats[person].len(), 8);
        }
        let mut out = [0; FILE];
        let n = s.encode(&mut out).unwrap();
        assert_eq!(State::decode(&out[..n]), Some(s.clone()));
        assert!(State::decode(&out[..n - 1]).is_none());
        s.places[0] = 9;
        let n = s.encode(&mut out).unwrap();
        assert!(State::decode(&out[..n]).is_none());
        println!("largest state: {n} bytes");
    }
}
