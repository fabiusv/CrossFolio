"""Build de.bin and en.bin, the keyboard's language models.

    python3 build_model.py DATA_DIR OUTPUT_DIR [--holdout DIR]

DATA_DIR holds de_50k.txt and en_50k.txt (github.com/hermitdave/FrequencyWords, content/2018)
and deu.tsv.bz2 and eng.tsv.bz2 (downloads.tatoeba.org/exports/per_language). Model.h reads the
result. --holdout keeps every 200th sentence out of the model and writes it there for tests.
"""
import argparse
import bz2
import collections
import concurrent.futures
import math
import pathlib
import re
import struct
import zlib

LANGS = (("de", "deu"), ("en", "eng"))
WORD = re.compile(r"[^\W\d_]+(?:['’-][^\W\d_]+)*|[.!?;:]")
END = set(".!?;:")
# Tatoeba uses these names in a large share of its sentences.
NAMES = {"tom", "toms", "tom's", "mary", "marys", "mary's", "maria", "marias", "john", "johns", "john's"}
# Words for task titles. Apps with the task profile treat them as common.
TASK_WORDS = {
    "de": """
        heute holen hallo helfen morgen montag mittwoch müll milch miete anrufen antworten antrag anmeldung anmelden
        angebot abholen abgeben absagen abschicken abend arbeit arzt apotheke anfangen aufgabe aufräumen ausschalten
        bestellen bezahlen besorgen besuchen besprechen bescheid bericht bestätigen bearbeiten buchen buch bücher
        büro brief brot bahn bank blumen dienstag donnerstag drucken danke dokumente datei denken durchlesen
        einkaufen einkauf einladen eintragen einpacken einreichen essen erledigen erinnern erstellen freitag fragen
        fahren fertig frühstück familie fahrrad flüge für geburtstag geschenk gehen geld gemüse gießen getränke
        geschäft haus hund heizung handy informieren januar kaufen kaffee kochen kinder kündigen klären kalender
        küche lesen lernen liste laufen liefern machen mail meeting mitbringen mitnehmen melden nachricht nachfragen
        nachmittag nächste notizen nummer öffnen online organisieren paket planen projekt prüfen post putzen
        pflanzen papier passwort rechnung reservieren reparieren reise rufen rückgabe schreiben schicken schlüssel
        schule samstag sonntag senden suchen sparen später sport steuer termin treffen telefon ticket training
        tanken überweisen überprüfen unterlagen urlaub vereinbaren verschieben vorbereiten vertrag versenden
        verlängern woche wochenende wohnung wasser waschen wäsche wecker wechseln warten zahlen zeitung zurück zug
        abstimmen abonnieren ausfüllen ausdrucken ausleihen abfahrt bahnhof bäckerei bibliothek besorgungen
        bewerbung besprechung bestellung einkaufsliste erinnerung einladung fenster fertigstellen gebühren impfung
        jahrestag kontrollieren krankenkasse kündigung laden leihen medikamente nachbestellen notieren plan quittung
        rezept spazieren theater überweisung vorlesen werkstatt zahnarzt zimmer zurückbringen Rückruf Todo Firmware
        Akku WLAN Steuererklärung Arzttermin Zahnarzttermin Müll E-Mail Laptop Backup Update App BOOX Picco Pico
        iPhone
    """,
    "en": """
        hello help health home house hotel today tomorrow tonight tuesday thursday appointment arrange ask apply
        application answer address add account after afternoon buy book bring birthday bread breakfast bank bike
        bills books budget call cancel check clean collect confirm coffee change contact calendar cook doctor
        delivery dinner dentist documents drive download draft email exercise evening event finish follow friday
        friends flight family find flowers file fix food feedback groceries gym gift garden grocery insurance
        invoice january keys kitchen kids lunch laundry list leave library letter meeting monday milk message
        morning make money notes next night office order online organize open pick pay payment prepare project plan
        phone parcel package plants print proposal read review reply report return reminder reserve renew repair
        rent run send saturday sunday shop shopping schedule school submit study start setup share sign sleep
        tickets train travel task take time team test update upload visit vacation work weekend week wednesday write
        water wash walk watch with yesterday arrive attend backup balance battery bedtime booking borrow cancelled
        charger cleaning clothes concert conference cookbook deadline deposit discuss electricity forms garage
        homework hospital interview medicine monthly packing paperwork pickup prescription purchase reading receipt
        recycle register reservation service station supplies transfer wedding weekly workout todo firmware wifi app
        laptop BOOX Picco Pico iPhone predictive
    """,
}
# Names that lists of film subtitles and sentences lack, in both languages.
NAMES_TO_KNOW = """
    Aldi Lidl Rewe Edeka Netto Penny Kaufland Rossmann Müller Ikea Kallax Billy Obi Bauhaus Hornbach Decathlon Zara
    Zalando Amazon eBay Kleinanzeigen Vinted Otto Saturn MediaMarkt Tchibo Alnatura Denns Vileda Tesa Nivea Tempo
    DHL Hermes DPD GLS UPS BVG MVG HVV VBB Bahncard Flixbus Uber Bolt Airbnb Booking Lufthansa Ryanair Easyjet
    Spotify Netflix YouTube Google Apple Microsoft Samsung Sony Nintendo PlayStation Xbox Kindle Tolino Boox iPhone
    iPad MacBook Android Windows Linux Ubuntu WhatsApp Signal Telegram Discord Slack Zoom Teams Outlook Gmail
    Instagram TikTok Facebook LinkedIn Reddit Twitter PayPal Klarna Revolut Sparkasse Volksbank Commerzbank Postbank
    Visa Mastercard Elster Schufa AOK Barmer Allianz HUK Vodafone Telekom Fritzbox Notion Figma Canva Zotero Obsidian
    Jira GitHub GitLab Docker Kubernetes Python JavaScript React Claude ChatGPT Dropbox iCloud OneDrive CrossFolio
    CrossPoint Tesla Volkswagen Audi BMW Mercedes Toyota Shell Aral TÜV ADAC Kita Uni Mensa Yoga Pilates Zumba
    Kowalski Yilmaz Nguyen Schmidt Schneider Fischer Weber Wagner Becker Hoffmann Koch Richter Klein Wolf Schröder
""".split()
LEAST_PROBABILITY = 1e-6
MAX_LEN, SCALE, BLOCK, DISCOUNT = 23, 8, 32, 0.6
MIN_BIGRAM, MIN_TRIGRAM = 5, 10


def usable(word):
    try:
        raw = word.encode("latin-1")
    except UnicodeEncodeError:
        return False
    return len(raw) <= MAX_LEN and all(c.isalpha() or c in "'-" for c in word)


def sentences(path, holdout):
    with bz2.open(path, "rt", encoding="utf-8") as lines:
        for number, line in enumerate(lines):
            text = line.rstrip("\n").split("\t")[2].replace("’", "'")
            if number % 200 == 0 and holdout is not None:
                holdout.append(text)
                continue
            part = []
            for token in WORD.findall(text):
                if token in END:
                    if part:
                        yield part
                    part = []
                else:
                    part.append(token)
            if part:
                yield part


def quantize(p):
    return min(255, max(0, round(-math.log(max(p, 1e-14)) * SCALE)))


def build(short, long, data, output, holdout):
    held = [] if holdout else None
    text = list(sentences(data / f"{long}.tsv.bz2", held))
    if holdout:
        (holdout / f"{short}.txt").write_text("\n".join(held))
    # Words inside a sentence show their real case. A first word takes the usual case.
    inner = collections.Counter(w for s in text for w in s[1:])
    forms = collections.defaultdict(collections.Counter)
    for word, n in inner.items():
        forms[word.lower()][word] += n
    usual = {low: c.most_common(1)[0][0] for low, c in forms.items()}
    first = collections.Counter(usual.get(s[0].lower(), s[0].lower()) for s in text)
    for word, n in first.items():
        forms[word.lower()][word] += n
    subtitles = {}
    for line in (data / f"{short}_50k.txt").read_text().splitlines():
        word, n = line.split()
        subtitles[word] = int(n)
    rank = {w: i for i, w in enumerate(subtitles)}
    total = sum(sum(c.values()) for low, c in forms.items() if low not in NAMES)
    total_sub = sum(subtitles.values())
    probability, tasks = {}, set()
    for low in forms.keys() | subtitles.keys():
        count = sum(forms[low].values()) if low in forms else 0
        keep = count >= 5 or (count >= 2 and low in rank) or rank.get(low, 1 << 30) < 30000
        if not keep or len(low) == 1 and low not in {"a", "i", "o"}:
            continue
        p = subtitles.get(low, 0) / total_sub / 2 + (0 if low in NAMES else count / total / 2)
        variants = forms.get(low) or {low: 1}
        whole = sum(variants.values())
        for form, n in variants.items():
            if n / whole >= 0.05 and usable(form) and not (len(form) > 4 and form.isupper()):
                probability[form] = max(probability.get(form, 0), p * n / whole)
    for word in TASK_WORDS[short].split():
        word = usual.get(word, word)
        probability[word] = max(probability.get(word, 0), LEAST_PROBABILITY)
        tasks.add(word)
    for word in NAMES_TO_KNOW:
        probability[word] = max(probability.get(word, 0), LEAST_PROBABILITY)
    text = [[usual.get(s[0].lower(), s[0].lower()), *s[1:]] for s in text]

    words = sorted(probability, key=lambda w: w.encode("latin-1"))
    ids = {w: i for i, w in enumerate(words)}
    start = len(words)  # sentence start, only ever a context
    assert start < 1 << 18
    rows = [[start, *(-1 if w.lower() in NAMES else ids.get(w, -1) for w in s)] for s in text]
    del text

    context = collections.Counter(w for r in rows for w in r[:-1] if w >= 0)
    pairs = collections.Counter((a << 18) | b for r in rows for a, b in zip(r, r[1:]) if a >= 0 and b >= 0)
    kept = sorted(k for k, n in pairs.items() if n >= MIN_BIGRAM)
    index = {k: i for i, k in enumerate(kept)}
    triples = collections.Counter()
    pair_context = collections.Counter()
    for r in rows:
        for a, b, c in zip(r, r[1:], r[2:]):
            if a < 0 or b < 0:
                continue
            i = index.get((a << 18) | b)
            if i is None:
                continue
            pair_context[i] += 1
            if c >= 0 and ((b << 18) | c) in index:
                triples[(i << 18) | c] += 1

    def pack(word, p):
        return word | quantize(p) << 18

    # P(w|v) = seen(w|v) + rest(v) * P(w), and the same again for two words of context.
    bigram_start, bigrams, bigram_rest = [0] * (start + 2), [], [1.0] * (start + 1)
    for key in kept:
        a, b = key >> 18, key & (1 << 18) - 1
        p = (pairs[key] - DISCOUNT) / context[a]
        bigrams.append(pack(b, p))
        bigram_rest[a] -= p
        bigram_start[a + 1] += 1
    for i in range(start + 1):
        bigram_start[i + 1] += bigram_start[i]
    trigram_context, trigram_start, trigrams, trigram_rest = [], [], [], []
    for key in sorted(k for k, n in triples.items() if n >= MIN_TRIGRAM):
        i, c = key >> 18, key & (1 << 18) - 1
        if not trigram_context or trigram_context[-1] != i:
            trigram_context.append(i)
            trigram_start.append(len(trigrams))
            trigram_rest.append(1.0)
        p = (triples[key] - DISCOUNT) / pair_context[i]
        trigrams.append(pack(c, p))
        trigram_rest[-1] -= p
    trigram_start.append(len(trigrams))

    # Letter model: how likely an unknown word is a real one. 27 symbols, two of context.
    letters = collections.Counter()
    fold = str.maketrans("äöüéèêáàâíóôúçñ", "aoueeeaaaiooucn".replace(" ", ""))
    for word, p in probability.items():
        codes = [0, 0, *(ord(c) - 96 for c in word.lower().replace("ß", "ss").translate(fold) if "a" <= c <= "z"), 0]
        for a, b, c in zip(codes, codes[1:], codes[2:]):
            letters[a, b, c] += p ** 0.5
    letter_table = bytearray()
    for a in range(27):
        for b in range(27):
            whole = sum(letters[a, b, c] for c in range(27))
            for c in range(27):
                letter_table.append(quantize((letters[a, b, c] + 0.002) / (whole + 27 * 0.002)))

    packed, blocks, previous = bytearray(), [], b""
    for i, word in enumerate(words):
        raw = word.encode("latin-1")
        if i % BLOCK == 0:
            blocks.append(len(packed))
            previous = b""
        shared = 0
        while shared < min(len(raw), len(previous)) and raw[shared] == previous[shared]:
            shared += 1
        packed += bytes((shared, len(raw) - shared, quantize(probability[word])))
        packed += raw[shared:]
        previous = raw

    sections = [struct.pack(f"<{len(blocks)}I", *blocks), bytes(packed), struct.pack(f"<{len(bigram_start)}I", *bigram_start),
                struct.pack(f"<{len(bigrams)}I", *bigrams), bytes(quantize(max(p, 1e-9)) for p in bigram_rest),
                struct.pack(f"<{len(trigram_context)}I", *trigram_context),
                struct.pack(f"<{len(trigram_start)}I", *trigram_start), struct.pack(f"<{len(trigrams)}I", *trigrams),
                bytes(quantize(max(p, 1e-9)) for p in trigram_rest), bytes(letter_table),
                struct.pack(f"<{len(tasks) + 1}I", len(tasks), *sorted(ids[w] for w in tasks))]
    header_size = 4 * (4 + len(sections))
    offsets, body = [], bytearray()
    for section in sections:
        offsets.append(header_size + len(body))
        body += section + bytes(-len(section) % 4)
    header = struct.pack(f"<4s3I{len(offsets)}I", b"CFK2", len(words), len(trigram_context), header_size + len(body), *offsets)
    (output / f"{short}.bin").write_bytes(header + body)
    print(short, len(words), "words,", len(bigrams), "pairs,", len(trigrams), "triples,", len(header) + len(body), "bytes")


if __name__ == "__main__":
    args = argparse.ArgumentParser()
    args.add_argument("data", type=pathlib.Path)
    args.add_argument("output", type=pathlib.Path)
    args.add_argument("--holdout", type=pathlib.Path)
    args = args.parse_args()
    with concurrent.futures.ProcessPoolExecutor(2) as pool:
        for job in [pool.submit(build, *lang, args.data, args.output, args.holdout) for lang in LANGS]:
            job.result()
    # The build cannot see changes in embedded files, but it follows this header.
    names = [args.output / f"{short}.bin" for short, _ in LANGS]
    sums = " ".join(f"{zlib.crc32(name.read_bytes()):08x}" for name in names)
    (args.output / "ModelVersion.h").write_text(f"// Written by build_model.py: {sums}\n")
