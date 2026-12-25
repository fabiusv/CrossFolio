extern crate alloc;
#[path = "../../../src/model.rs"]
pub mod model;
#[cfg(test)]
mod tests {
    use super::model::*;
    #[test]
    fn edits_survive_restart() {
        let mut s = State::fixture("2026-12-25");
        assert_eq!(s.tasks[1].due, "2026-12-25");
        s.add("Käse \"groß\"".into(), String::new()).unwrap();
        let mut out = [0; CAP];
        let n = s.encode(&mut out).unwrap();
        let mut s = State::decode(&out[..n]).unwrap();
        assert_eq!(s.tasks[0].title, "Käse \"groß\"");
        assert_eq!(s.pending(), 1);
        assert!(s.sync(&mut MockApi { online: false }).is_err());
        assert_eq!(s.pending(), 1);
        s.tasks[0].deleted = true;
        s.sync(&mut MockApi { online: true }).unwrap();
        assert_eq!(s.pending(), 0);
        assert_eq!(s.tasks.len(), 6);
        assert!(State::decode(&out[..n - 1]).is_none());
        out[14] ^= 1;
        assert!(State::decode(&out[..n]).is_none());
    }
    #[test]
    fn dates() {
        assert!(date("2028-02-29"));
        for bad in ["2026-02-29", "2026-12-32", "2026-00-01", "ä", "2026-+1-12"] {
            assert!(!date(bad))
        }
    }
    #[test]
    fn full() {
        let mut s = State::fixture("");
        while s.tasks.len() < LIMIT {
            s.add("x".repeat(TITLE), String::new()).unwrap()
        }
        assert!(s.add("last".into(), String::new()).is_err());
        assert!(s.encode(&mut [0; CAP]).is_some());
    }
}
