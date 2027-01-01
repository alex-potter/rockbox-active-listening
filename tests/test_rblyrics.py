"""Run with: python3 -m unittest discover tests   (needs ffmpeg)"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
from pathlib import Path
from unittest import mock
from urllib.parse import parse_qs, urlparse

SCRIPT = Path(__file__).parent.parent / "cli" / "rblyrics"
sys.dont_write_bytecode = True
_loader = SourceFileLoader("rblyrics", str(SCRIPT))
rb = module_from_spec(spec_from_loader("rblyrics", _loader))
sys.modules["rblyrics"] = rb
_loader.exec_module(rb)

TIMED = "[00:00.50] First\n[00:01.00] Second"


def record(**changes):
    base = dict(trackName="Song", artistName="Band", albumName="Album",
                duration=2, instrumental=False, syncedLyrics=TIMED,
                plainLyrics="First\nSecond")
    return {**base, **changes}


def song(**changes):
    base = dict(path=Path("x.flac"), title="Song", artist="Band", album="Album",
                duration=2.0)
    return rb.Song(**{**base, **changes})


class Matching(unittest.TestCase):
    def test_clean_title(self):
        for raw, want in {
            "Song (2009 Remaster)": "Song", "Song - Remastered 2011": "Song",
            "Song (feat. Someone)": "Song", "Song feat. Someone": "Song",
            "Song (Live)": "Song (Live)", "Left - Right": "Left - Right",
            "Defeat": "Defeat", "(Remastered)": "(Remastered)",
        }.items():
            self.assertEqual(rb.clean_title(raw), want)

    def test_prefers_timed_then_album_then_duration(self):
        plain = record(syncedLyrics=None)
        other = record(albumName="Best Of", syncedLyrics="[00:01.00] other")
        self.assertEqual(rb.pick(song(), [plain, other]).text, rb.MADE_BY + "[00:01.00] other\n")
        self.assertEqual(rb.pick(song(), [other, record()]).text, rb.MADE_BY + TIMED + "\n")

    def test_wrong_duration_is_not_used_as_timed(self):
        self.assertEqual(rb.pick(song(), [record(duration=9)]).kind, "plain")
        self.assertIsNone(rb.pick(song(), [record(duration=90)]))

    def test_rejects_other_songs(self):
        self.assertIsNone(rb.pick(song(), [record(trackName="Song Two")]))
        self.assertIsNone(rb.pick(song(), [record(artistName="Others")]))
        self.assertIsNone(rb.pick(song(), [record(trackName="Song (Live)")]))

    def test_timed_for_a_longer_version(self):
        late = record(syncedLyrics=TIMED + "\n[01:00.00] Third")
        self.assertEqual(rb.pick(song(), [late]).kind, "plain")
        # an empty end marker does not count
        marker = record(syncedLyrics=TIMED + "\n[01:00.00]")
        self.assertEqual(rb.pick(song(), [marker]).kind, "timed")

    def test_records_without_words(self):
        for text in ("Artist: Band\nTitle: Song", "[00:01.00]"):
            r = record(syncedLyrics=None, plainLyrics=text)
            self.assertIsNone(rb.pick(song(), [r]), text)

    def test_word_timing(self):
        words = """version: '1.0'
metadata:
  title: Song
lines:
- text: 'It''s: me'
  start_ms: 500
  end_ms: 1200
  words:
  - text: 'It''s: '
    start_ms: 500
  - text: me
    start_ms: 900
- text: Again
  start_ms: 9000
  words:
  - text: Again
    start_ms: 9000
plain: |-
  It's: me
"""
        want = "[00:00.50]<00:00.50>It's: <00:00.90>me\n[00:01.20]\n" \
               "[00:09.00]<00:09.00>Again"
        self.assertEqual(rb.word_timed(words), want)
        self.assertEqual(rb.word_timed("lines:\n- text: |-\n    odd\n"), "")
        self.assertEqual(rb.word_timed(None), "")
        s = song(duration=10)
        found = rb.pick(s, [record(duration=10), record(
            duration=10, albumName="Other", lyricsfile=words)])
        self.assertEqual(found.text, rb.MADE_BY + want + "\n")

    def test_studio_title(self):
        for raw, want in {
            "Song (Live at The Hall, Town, 2/21/71)": "Song",
            "Song (McGaw Hall, Evanston, 11/01/73)": "Song", "Song [Demo]": "Song",
            "Song (1969 Mix)": "Song", "Song (Club Remix)": "Song (Club Remix)",
            "Live Forever": "Live Forever", "Song (Part 2)": "Song (Part 2)",
        }.items():
            self.assertEqual(rb.studio_title(raw), want)
        live = song(title="Song (Live)", duration=900)
        self.assertEqual(rb.pick_words(live, [record()]).kind, "plain")

    def test_accents_case_and_doubled_fields(self):
        s = song(title="Déjà Vu", artist="The Bänd")
        r = record(trackName="deja vu\x1fdeja vu", artistName="Band")
        self.assertEqual(rb.pick(s, [r]).kind, "timed")

    def test_title_of_embedded_cover_is_ignored(self):
        s = rb.song_from_probe(Path("a"), {
            "streams": [{"codec_type": "video", "tags": {"title": "cover.jpg"}},
                        {"codec_type": "audio", "tags": {"ARTIST": "Band"}}],
            "format": {"tags": {"TITLE": "Song"}}})
        self.assertEqual((s.title, s.artist), ("Song", "Band"))

    def test_embedded_tag_variants(self):
        for key in ("lyrics-eng", "LYRICS", "UNSYNCEDLYRICS", "USLT"):
            s = rb.song_from_probe(Path("a"), {"format": {"tags": {key: "hey"}}})
            self.assertEqual(s.embedded, "hey", key)


class Credits(unittest.TestCase):
    def test_lines(self):
        artist = lambda name: {"name": name}
        lines, players = rb.credit_lines([
            {"type": "producer", "artist": artist("P"), "attributes": []},
            {"type": "instrument", "artist": artist("A"),
             "attributes": ["guest", "drums (drum set)"]},
            {"type": "vocal", "artist": artist("B"), "attributes": ["lead vocals"]},
            {"type": "instrument", "artist": artist("B"), "attributes": ["guitar"]},
            {"type": "performance", "work": {"relations": [
                {"type": "composer", "artist": artist("A")},
                {"type": "lyricist", "artist": artist("A")}]}}])
        self.assertEqual(lines, [("lead vocals, guitar", "B"), ("drums", "A"),
                                 ("written by", "A"), ("produced by", "P")])
        self.assertEqual(players, 2)

    def recording(self, title, artist, **more):
        return {"title": title, "artist-credit": [{"name": artist}], **more}

    def test_samples_and_studios(self):
        other = self.recording("Loop", "Someone")
        sample = lambda direction: {"type": "samples material", "recording": other,
                                    "direction": direction}
        at = lambda name, area: {"type": "recorded at",
                                 "place": {"name": name, "area": {"name": area}}}
        lines = lambda *relations: rb.credit_lines(relations)[0]
        self.assertEqual(lines(sample("forward"), at("The Manor", "Oxfordshire")),
                         [("samples", "Loop by Someone"),
                          ("recorded at", "The Manor, Oxfordshire")])
        self.assertEqual(lines(sample("backward")), [("sampled by", "Loop by Someone")])
        self.assertEqual(lines(at("A", "X"), at("B", "Y"), at("A", "X")),
                         [("recorded at", "A, B")])

    def originals(self, *performances, writers=()):
        relations = [{"type": "performance", "begin": begin, "attributes": attributes,
                      "recording": self.recording("Song", artist)}
                     for artist, begin, attributes in performances]
        with mock.patch.object(rb, "mb_get", return_value={"relations": relations}):
            return rb.original_artist("id", "Nirvana", "1993", writers)

    def test_original_artist(self):
        bowie = ("Bowie", "1970-04-17", [])
        self.assertEqual(self.originals(("Nirvana", "1960", ["cover", "live"]), bowie,
                                        ("Bowie", "1979", ["live"])), ("Bowie", "1970"))
        self.assertEqual(self.originals(("Bowie", None, [])), ("Bowie", ""))
        self.assertEqual(self.originals(("Nirvana", "1987", []), ("Bowie", "1990", ["live"])),
                         ("Bowie", ""))
        self.assertEqual(self.originals(("Buggles", None, []), ("The Buggles", None, []),
                                        ("Asia", None, [])), ("Buggles", ""))
        self.assertEqual(self.originals(*[("Holly", "1957", [])] * 3,
                                        *[("Stones", "1964", [])] * 9), ("Holly", "1957"))
        # the writer sang it too
        lewis, berry = ("Lewis", "1958-02", []), ("Chuck Berry", "1958-03", [])
        self.assertEqual(self.originals(lewis, lewis, berry), ("Lewis", "1958"))
        self.assertEqual(self.originals(lewis, lewis, berry, writers=["Chuck Berry"]),
                         ("Chuck Berry", "1958"))
        self.assertIsNone(self.originals(lewis, ("Chuck Berry", None, []), lewis,
                                         writers=["Chuck Berry"]))
        # not clear who was first
        self.assertIsNone(self.originals(bowie, ("Other", None, [])))
        self.assertIsNone(self.originals(bowie, ("Bowie", None, []), ("Old", "1930", [])))
        self.assertIsNone(self.originals(("Nirvana", "1993", ["cover"])))

    def test_original_artist_must_be_older(self):
        relation = {"type": "performance", "attributes": [], "recording": {
            "artist-credit": [{"name": "Young", "artist": {"id": "y"}}]}}
        answers = {"work/w": {"relations": [relation]},
                   "artist/y": {"life-span": {"begin": "1986"}}}
        with mock.patch.object(rb, "mb_get", side_effect=lambda what, **_: answers[what]):
            self.assertIsNone(rb.original_artist("w", "Old", "1967"))
            self.assertEqual(rb.original_artist("w", "Old", "1999"), ("Young", ""))

    def test_upgrade_uses_the_known_release(self):
        track = {"title": "Song", "length": 2000, "recording": self.recording(
            "Song", "Band", relations=[
                {"type": "instrument", "artist": {"name": "A"}, "attributes": ["guitar"]},
                {"type": "performance", "attributes": ["cover"],
                 "work": {"id": "w", "relations": [
                     {"type": "writer", "artist": {"name": "B"}}]}}]),
            "artist-credit": [{"name": "Band"}]}
        answers = {"release/known": {"id": "known", "media": [{"tracks": [track]}]},
                   "work/w": {"relations": [{"type": "performance", "begin": "1970",
                              "attributes": [],
                              "recording": self.recording("Song", "First")}]}}
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch.object(rb, "mb_get", side_effect=lambda what, **_: answers[what]), \
                mock.patch.object(rb, "read_song", side_effect=lambda path: song(
                    path=path, title="Song", artist="Band", album="Album", duration=2)):
            Path(folder, "Song.flac").touch()
            sheet = Path(folder, rb.CREDITS_FILE)
            sheet.write_text("# from https://musicbrainz.org/release/known\n[0|Song]\n")
            args = argparse.Namespace(paths=[Path(folder)], exclude=[], force=False,
                                      upgrade=True, dry_run=False)
            self.assertTrue(rb.outdated(Path(folder)))
            with mock.patch("builtins.print"), mock.patch.object(rb, "wiki", return_value={}):
                self.assertEqual(rb.credits(args), 0)
            self.assertIn("guitar\tA\nwritten by\tB\noriginally by\tFirst, 1970\n",
                          sheet.read_text())
            self.assertFalse(rb.outdated(Path(folder)))

    def test_album_title(self):
        for raw, want in {"Yanqui U.X.O. [PCD-5680]": "Yanqui U.X.O.",
                          "2001 - Album (Deluxe Edition)": "Album",
                          "City (DYMC-029)": "City", "1989": "1989", "HUMBLE. - Single": "HUMBLE.",
                          "Zoolook (Polydor, 28MM 0413, Japan)": "Zoolook", "(What's the Story)": "(What's the Story)",
                          }.items():
            self.assertEqual(rb.album_title(raw), want)


    def test_match_release_by_length(self):
        songs = [song(title=f"Part {n}", duration=100 * n) for n in (1, 2, 3)]
        disc = [{"title": f"Pt. {n}", "length": 100000 * n + 2000} for n in (1, 2, 3)]
        self.assertEqual(rb.match_release(songs, {"media": [{"tracks": disc}]}),
                         dict(enumerate(disc)))
        disc[1]["length"] = 1000
        self.assertEqual(rb.match_release(songs, {"media": [{"tracks": disc}]}), {})


class Stories(unittest.TestCase):
    pages = {"Song (Band song)": "1993 single by Other Band", "Song": "1990 song by the Band",
             "Album": "1990 studio album by Band", "Second": "1990 film by Band"}
    texts = {"Song": "Intro. The guitar was recorded in a basement because of the noise.\n"
             "== Background ==\nHe wrote it because his brother borrowed the guitar.\n"
             "The singer wrote the lyrics in a van after losing the first demo.\n"
             "The guitar demo was recorded first and peaked at number one in the charts.\n"
             "== Reception ==\nOne critic loved the guitar demo recorded in the basement.\n",
             "Album": "== Recording ==\n\"Second\" was accidentally recorded without a drummer.\n"
             "The drums were recorded in a kitchen because of its echo.\n"
                      "The first demo was recorded for Hits Vol. 2 in one night.\n"}

    def wiki(self, titles, prop, **_):
        if prop == "extracts":
            return {"pages": [{"title": titles, "extract": self.texts[titles]}]}
        return {"pages": [{"title": t, "description": self.pages[t]} if t in self.pages
                          else {"title": t, "missing": True} for t in titles.split("|")]}

    def test_stories(self):
        entries = [(0, "a", song(title="Song")), (0, "b", song(title="Second (Live)"))]
        with mock.patch.object(rb, "wiki", side_effect=self.wiki):
            text = rb.with_stories("", entries)
        first, second = text.split("[0|b]")
        self.assertIn("CC BY-SA 4.0: https://en.wikipedia.org/wiki/Album "
                      "https://en.wikipedia.org/wiki/Song\n", first)
        told = lambda part: [line[6:] for line in part.splitlines() if line.startswith("story\t")]
        self.assertEqual(told(first)[0], "The singer wrote the lyrics in a van after losing "
                                         "the first demo.")
        self.assertEqual(told(second)[0], '"Second" was accidentally recorded without a drummer.')
        everything = " ".join(told(first) + told(second))
        self.assertEqual(everything.count("kitchen"), 1)
        self.assertIn("Hits Vol. 2 in one night.", everything)
        for wrong in ("noise", "brother", "charts", "critic"):
            self.assertNotIn(wrong, everything)

    def test_whole_stories(self):
        entries = [(0, "a", song(title="Song")), (0, "b", song(title="Song (Live)"))]
        with mock.patch.object(rb, "wiki", side_effect=self.wiki):
            whole = []
            text = rb.with_stories("", entries, whole)
        told = [line[6:] for line in text.splitlines() if line.startswith("story\t")]
        self.assertGreater(len(told), 1)
        self.assertEqual(len(told), len(set(told)))         # two takes, no story twice
        self.assertEqual([line.split("\t")[0] for line in whole], told)
        for line in whole:
            sentence, heading, *blocks = line.rstrip("\n").split("\t")
            self.assertIn(": ", heading)
            self.assertIn(sentence[1:], " ".join(blocks))

    def test_things_to_hear(self):
        usual = "guitar, lead vocals\tAnn\nproduced by\tPat\n"
        sections = [usual, usual + "cello\tKay\n", usual, usual, usual,
                    "guitar\tAnn\nproduced by\tSam\noriginally by\tThe Others, 1970\n"]
        songs = [song(duration=200.0) for _ in sections]
        songs[3].duration = 425.0
        told = rb.things_to_hear(sections, songs)
        self.assertEqual(told[0], [])
        self.assertEqual(told[1], ["Listen for the cello: Kay. No other song on the album has it."])
        self.assertEqual(told[3], ["The longest song on the album: 7:05 minutes."])
        self.assertEqual(told[5], ["A cover of The Others, 1970. Listen for what they changed.",
                                   "Produced by Sam, unlike most of the album."])

    def test_artist_must_have_made_the_album(self):
        def wiki(titles="", prop="", **_):
            if prop == "description":
                return {"pages": [{"title": "Air (band)", "description": "French music duo"},
                                  {"title": "Air", "description": "Mixture of gases"}]}
            return {"pages": [{"extract": "Air made Moon Safari."}]}
        with mock.patch.object(rb, "wiki", side_effect=wiki):
            self.assertEqual(rb.find_artist("Air", ["Moon Safari"]), "Air (band)")
            self.assertIsNone(rb.find_artist("Air", ["Another Album"]))
            self.assertIsNone(rb.find_artist("Various Artists", ["Moon Safari"]))

    def test_link_names_a_song_for_its_cover(self):
        with tempfile.TemporaryDirectory() as root:
            for who, album in (("One", "First"), ("Two", "Second")):
                folder = Path(root, who, album)
                folder.mkdir(parents=True)
                Path(folder, "01 A.flac").touch()
                Path(folder, rb.CREDITS_FILE).write_text(
                    f"# top\n[0|01 A]\n@title\tA\n@artist\t{who}\n@album\t{album}\nproduced by\tPat\n")
            self.assertEqual(rb.connect([Path(root, "One", "First"), Path(root, "Two", "Second")]), 2)
            self.assertIn('link\tPat also produced "Second" by Two.\t../../Two/Second/01 A.flac\tSecond\tTwo\n',
                          Path(root, "One", "First", rb.CREDITS_FILE).read_text())

    def test_no_loose_quotes(self):
        self.assertEqual(list(rb.own_words('Ann said "We did it at night. It was cold," she said. Then they left.')),
                         ['Ann said "We did it at night.', 'Then they left.'])

    def test_people_must_have_worked_with_the_band(self):
        texts = {"Pat Smith": "Pat.\n\n== Career ==\nPat Smith refused to record Band in a studio and "
                              "used a kitchen instead.\nSmith was accidentally named after a dream.",
                 "Sam Jones": "Sam.\n\n== Career ==\nSam Jones wrote a novel about a secret dream."}
        def wiki(titles="", prop="", **_):
            if prop == "description":
                return {"pages": [{"title": t, "description": "Welsh record producer"}
                                  for t in titles.split("|") if t in texts]}
            return {"pages": [{"extract": texts[titles]}]}
        with mock.patch.object(rb, "wiki", side_effect=wiki):
            found, used = rb.people_stories(["produced by\tPat Smith, Sam Jones\n"], "Band", {})
        self.assertEqual(used, ["Pat Smith"])
        self.assertEqual([sentence for _, sentence in found],
                         ["Pat Smith refused to record Band in a studio and used a kitchen instead."])

    def test_instrument(self):
        pages = {"pages": [{"title": "Cello", "description": "Bowed string instrument",
                            "extract": "The cello is big.\n\n== History ==\nOld."}]}
        with mock.patch.object(rb, "wiki", return_value=pages):
            self.assertEqual(rb.instrument_passage("cello", {}), ("Cello", ["The cello is big."]))
        with mock.patch.object(rb, "wiki", return_value={"pages": [{"title": "Saw"}]}):
            self.assertIsNone(rb.instrument_passage("saw", {}))

    def test_no_phonetic_spelling(self):
        self.assertEqual(rb.paragraphs("The cello ( VY-\u0259-l\u0259n, Italian: [t\u0283\u025bllo]) is low (or not).\n\nB"),
                         ["The cello is low (or not).", "B"])

    def test_passage(self):
        self.assertEqual(rb.passage(["a" * 500, "b"], 0), ["a" * 500])
        self.assertEqual(rb.passage(["x", "short", "next"], 1), ["short", "next"])
        long = rb.passage(["One sentence here. " * 400], 0)[0]
        self.assertTrue(len(long) <= rb.LONGEST and long.endswith("here."))

    def test_same_story(self):
        self.assertTrue(rb.same_story("The drums were recorded in a kitchen.",
                                      "Drums were recorded separately in the kitchen."))
        self.assertFalse(rb.same_story("The drums were recorded in a kitchen.",
                                       "The singer wrote the words in a van."))

    def test_what_became_of_an_album(self):
        text = ("Album is the first album by Band. It reached number one in the charts of Wales. It has sold "
                "two million copies worldwide. He won a prize for the cover of the album. "
                "The album won the Grand Prize of Wales in 1991.\n\n== Recording ==\nIt topped the bill.")
        with mock.patch.object(rb, "wiki", return_value={"pages": [{"extract": text}]}):
            self.assertEqual(rb.outcomes("Album", "Album"), [
                "Album reached number one in the charts of Wales.",
                "Album has sold two million copies worldwide.",
                "Album won the Grand Prize of Wales in 1991."])

    def test_album_facts(self):
        at = "recorded at\tThe Manor, Oxfordshire\n"
        self.assertEqual(rb.album_facts(["@date\t1973-05-25\n" + at, at, "x"]),
                         "Recorded at The Manor, Oxfordshire. Released on 25 May 1973.")
        self.assertEqual(rb.album_facts(["", at, "x"]), "")

    def test_connections(self):
        def sheet(folder, artist, album, *songs):
            path = Path(folder, album)
            path.mkdir()
            (path / rb.CREDITS_FILE).write_text("# top\n" + "".join(
                f"[0|{title}]\n@title\t{title}\n@artist\t{who}\n@album\t{album}\n{lines}"
                for title, who, lines in [(t, artist, l) if isinstance(l, str) else (t, *l)
                                          for t, l in songs]))
            return path
        with tempfile.TemporaryDirectory() as root:
            one = sheet(root, "One", "First", ("A", "guitar\tAnn\nproduced by\tPat, Sam\n"
                        "story\tOnce.\nafter\tGold.\n"), ("B", ("One feat. Zed", "samples\tC by fun.\n")),
                        ("D", ("One", "recorded at\tRecord Plant, New York\n")))
            two = sheet(root, "fun.", "Second", ("C", "produced by\tPat\nbass\tAnn\n"),
                        ("E", "recorded at\tRecord Plant, Sausalito\n"))
            self.assertEqual(rb.connect([one, two]), 5)
            text = (one / rb.CREDITS_FILE).read_text()
            self.assertIn("story\tOnce.\nlink\tAnn also plays on \"Second\" by fun.\n"
                          "link\tPat also produced \"Second\" by fun.\nafter\tGold.\n", text)
            self.assertIn("link\tYou have \"C\" by fun., which this song samples.\n", text)
            self.assertNotIn("Record Plant too", text)      # not the same one
            self.assertEqual(rb.connect([one, two]), 5)     # again: nothing doubled
            self.assertEqual((one / rb.CREDITS_FILE).read_text(), text)

    def test_nothing_known(self):
        with mock.patch.object(rb, "wiki", return_value={}):
            self.assertEqual(rb.with_stories("", [(0, "a", song())]), "")


class Sync(unittest.TestCase):
    LINES = ["alpha beta gamma", "delta epsilon zeta", "eta theta iota", "kappa lambda mu",
             "nu xi omicron", "pi rho sigma", "one two three", "four five six", "seven eight nine"]

    def lyrics(self):
        return "".join(f"[00:{10 + 4 * i:02}.00]<00:{10 + 4 * i:02}.00>{line}\n"
                       for i, line in enumerate(self.LINES))

    def heard(self, later):
        return [(10 + 4 * i + n * 0.5 + later - rb.HEARD_EARLY, word)
                for i, line in enumerate(self.LINES) for n, word in enumerate(line.split())]

    def test_only_the_start_of_a_line_has_a_time(self):
        self.assertEqual(rb.lyric_words("[00:05.00]<00:05.00>Two <00:06.00>words\n"
                                        "[re:x]\n[00:01.00][00:09.00]Hey!\n[00:10.00]\n"),
                         [(1, "hey"), (5, "two"), (None, "words"), (9, "hey")])

    def test_late_lyrics(self):
        words = rb.lyric_words(self.lyrics())
        for later in (-1.2, 0, 0.9):
            found = rb.judge([rb.differences(words, self.heard(later), 5)])
            self.assertAlmostEqual(found, later)

    def test_unclear(self):
        words = rb.lyric_words(self.lyrics())
        self.assertIsNone(rb.judge([rb.differences(words, [(11, "other"), (12, "words")], 5)]))
        self.assertIsNone(rb.judge([[0.0, 0.1, 0.0], [1.5, 1.4, 1.5]]))     # drifting apart
        self.assertIsNone(rb.judge([[0.0, 2.0, 4.0, 6.0, 8.0, 9.0]]))

    def test_the_whole_song_must_agree(self):
        late = [-1.2 - rb.HEARD_EARLY] * 8
        self.assertTrue(rb.confirmed(-1.2, late))
        self.assertFalse(rb.confirmed(-1.2, late[:7]))          # too few lines
        self.assertFalse(rb.confirmed(7.7, late))               # a chorus mistaken for another
        self.assertFalse(rb.confirmed(-1.2, late[:4] + [0.0, 3.0, 5.0, 9.0]))

    def test_offset(self):
        self.assertEqual(rb.with_offset("[00:01.00]a\n", -1.1), "[offset:1100]\n[00:01.00]a\n")
        self.assertEqual(rb.with_offset("[re:x]\n[offset:+500]\n[00:01.00]a\n", 0.5),
                         "[re:x]\n[00:01.00]a\n")

    def test_files(self):
        with tempfile.TemporaryDirectory() as root:
            for name, text in (("late", self.lyrics()), ("mine", rb.TAPPED + "\n" + self.lyrics())):
                Path(root, name + ".flac").touch()
                Path(root, name + ".lrc").write_text(text)
            args = argparse.Namespace(paths=[Path(root)], exclude=[], dry_run=False, force=False,
                                      model="", device="cpu", threads=0)
            whisper = mock.Mock()
            with mock.patch.dict(sys.modules, faster_whisper=whisper), \
                    mock.patch.object(rb, "listen", return_value=self.heard(-1.2)) as listen, \
                    mock.patch.object(rb, "read_song", return_value=song(duration=40.0)), \
                    mock.patch("builtins.print"):
                rb.sync(args)
                late = Path(root, "late.lrc").read_text()
                self.assertEqual(late, "[re:synced]\n[offset:1200]\n" + self.lyrics())
                self.assertEqual(Path(root, "mine.lrc").read_text(), rb.TAPPED + "\n" + self.lyrics())
                calls = listen.call_count
                rb.sync(args)           # done before: nothing to do
                self.assertEqual(listen.call_count, calls)
                args.force = True       # and it takes the offset into account
                with mock.patch.object(rb, "differences", return_value=[-rb.HEARD_EARLY] * 6):
                    rb.sync(args)
                self.assertEqual(Path(root, "late.lrc").read_text(), late)


class CueSheets(unittest.TestCase):
    def test_shift(self):
        text = "[ti:x]\n[offset:+500]\n[00:01.00][00:09.00]<00:01.00>Hey <00:01.50>you"
        self.assertEqual(rb.shift(text, 100, 105), [(100.5, "<01:40.50>Hey <01:41.00>you")])


class FakeLrclib(BaseHTTPRequestHandler):
    hits, busy = [], 0

    published = []

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        if self.path == "/request-challenge":
            code, body = 200, {"prefix": "abc", "target": "00FF" + "0" * 60}
        else:
            digest = hashlib.sha256(
                self.headers["X-Publish-Token"].replace(":", "", 1).encode()).hexdigest()
            self.published.append((self.path, digest <= "00ff" + "0" * 60, body))
            code, body = 201, None
        data = json.dumps(body).encode() if body else b""
        self.send_response(code)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    at_once, most_at_once, count = 0, 0, threading.Lock()

    def do_GET(self):
        with self.count:
            FakeLrclib.at_once += 1
            FakeLrclib.most_at_once = max(self.at_once, self.most_at_once)
        time.sleep(0.02)
        with self.count:
            FakeLrclib.at_once -= 1
        url = urlparse(self.path)
        title = parse_qs(url.query)["track_name"][0]
        self.hits.append((url.path, title, self.headers["User-Agent"]))
        code, body = 404, {}
        if title == "Broken":
            code = 400
        elif title == "Busy" and FakeLrclib.busy < 1:
            FakeLrclib.busy += 1
            code = 503
        elif url.path == "/search":
            code, body = 200, []
            if title == "Untimed":
                body = [record(trackName="Untimed", syncedLyrics=None)]
            elif title in ("Timed", "Busy"):
                body = [record(trackName=title)]
            elif title == "Quiet":
                body = [record(trackName=title, instrumental=True,
                               syncedLyrics=None, plainLyrics=None)]
            elif title == "Common":     # a full page of other versions
                body = [record(trackName=title, duration=500)] * 20
        elif title == "Common":
            code, body = 200, record(trackName=title)
        data = json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *args):
        pass


class CommandLine(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = ThreadingHTTPServer(("127.0.0.1", 0), FakeLrclib)
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.album = Path(tmp.name, "Album")
        self.album.mkdir()
        self.cache = str(Path(tmp.name, ".cache"))
        FakeLrclib.hits.clear()
        FakeLrclib.busy = 0

    def make(self, title, ext="flac", **tags):
        path = self.album / f"{title or 'untagged'}.{ext}"
        tags = {"title": title, "artist": "Band", "album": "Album", **tags}
        meta = [a for k, v in tags.items() for a in ("-metadata", f"{k}={v}")]
        subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                        "anullsrc=r=8000:cl=mono", "-t", "2", *meta, str(path)],
                       check=True, stdin=subprocess.DEVNULL)
        return path

    def run_cli(self, *args, answers=None):
        port = self.server.server_address[1]
        where = [] if answers is not None else [str(self.album)]
        return subprocess.run(
            [sys.executable, str(SCRIPT), *args, *where],
            capture_output=True, text=True, input=answers or "",
            env={**os.environ, "RBLYRICS_API": f"http://127.0.0.1:{port}",
                 "RBLYRICS_GAP": "0", "XDG_CACHE_HOME": self.cache})

    def files(self):
        return {p.name for p in self.album.iterdir()
                if p.suffix in (".lrc", ".txt") or p.name.startswith(".")}

    def test_whole_album(self):
        for title in ("Timed", "Untimed", "Quiet", "Busy", "Unknown"):
            self.make(title)
        self.make("", artist="")
        result = self.run_cli("fetch")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.files(),
                         {"Timed.lrc", "Untimed.txt", "Quiet.lrc", "Busy.lrc"})
        self.assertEqual((self.album / "Timed.lrc").read_text(),
                         rb.MADE_BY + TIMED + "\n")
        self.assertIn("1 not found", result.stdout)
        self.assertIn("1 no title/artist tag", result.stdout)
        self.assertEqual({h[2] for h in FakeLrclib.hits}, {rb.USER_AGENT})
        self.assertEqual(FakeLrclib.most_at_once, 1)

        # a second run only retries what is missing
        FakeLrclib.hits.clear()
        self.run_cli("fetch")
        self.assertEqual(FakeLrclib.hits, [])   # the miss is remembered
        self.cache += "2"
        self.run_cli("fetch")
        self.assertEqual({h[1] for h in FakeLrclib.hits}, {"Unknown"})
        status = self.run_cli("status").stdout.splitlines()[-1].split()
        self.assertEqual(status, ["2", "1", "1", "2", "total"])

    # the number of the "library" choice depends on what is plugged in here
    library = property(lambda self: len(rb.find_players()) + 1)

    def test_copy_to_player(self):
        self.make("Timed")
        self.make("Computer only")
        (self.album / "Timed.lrc").write_text("[00:01.00] new\n")
        (self.album / "Computer only.lrc").write_text("[00:01.00] x\n")
        source, player = self.album.parent, self.album.parent / "player"
        (player / "Album").mkdir(parents=True)
        (player / "Album" / "Timed.mp3").touch()    # another format is fine
        (player / "Album" / "Timed.txt").write_text("untimed\n")
        command = [sys.executable, str(SCRIPT), "copy", str(source), str(player),
                   "--exclude", "player"]
        out = subprocess.run(command, capture_output=True, text=True).stdout
        self.assertIn("1 lyrics files copied, 0 already there, 1 for songs", out)
        self.assertEqual((player / "Album" / "Timed.lrc").read_text(),
                         "[00:01.00] new\n")
        self.assertFalse((player / "Album" / "Computer only.lrc").exists())
        out = subprocess.run(command, capture_output=True, text=True).stdout
        self.assertIn("0 lyrics files copied, 1 already there", out)

    def test_wizard(self):
        self.make("Timed")
        books = self.album / "Audiobooks"
        books.mkdir()
        (books / "Book.flac").write_bytes((self.album / "Timed.flac").read_bytes())
        folder = self.album
        result = self.run_cli(answers=f"99\n{self.library}\n/no/such/folder\n{folder}\ny\nn\n")
        self.assertIn("That is not a folder", result.stdout)
        self.assertIn("1 songs: 0 with timed", result.stdout)
        self.assertEqual((self.files(), FakeLrclib.hits), (set(), []))
        result = self.run_cli(answers=f"{folder}\n\n\nn\nn\n")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.files(), {"Timed.lrc"})
        self.assertFalse((books / "Book.lrc").exists())
        self.assertNotEqual(self.run_cli(answers="").returncode, 0)

    def test_share(self):
        lines = "[00:01.00]One\n[00:03.00]Two\n[00:05.00]\n[00:09.00]Three\n[00:12.00]Four\n"
        for title in ("Mine", "Common", "Hasty", "Downloaded"):
            self.make(title)
            text = {"Hasty": "[00:01.00]a\n[00:01.10]b\n[00:01.20]c\n[00:01.30]d\n"}
            marker = rb.MADE_BY if title == "Downloaded" else rb.TAPPED + "\n"
            (self.album / f"{title}.lrc").write_text(marker + text.get(title, lines))
        FakeLrclib.published.clear()
        run = lambda answers: subprocess.run(
            [sys.executable, str(SCRIPT), "share", str(self.album)], capture_output=True,
            text=True, input=answers, env={
                **os.environ, "XDG_CACHE_HOME": self.cache, "RBLYRICS_GAP": "0",
                "RBLYRICS_API": f"http://127.0.0.1:{self.server.server_address[1]}"})
        self.assertIn("3 songs that you timed", run("\n\n").stdout)
        self.assertEqual(FakeLrclib.published, [])      # no is the default

        out = run("\ny\n").stdout          # Common: no, Hasty: refused, Mine: yes
        self.assertIn("already has timed lyrics", out)
        self.assertIn("too fast", out)
        (where, solved, sent), = FakeLrclib.published
        self.assertEqual((where, solved, sent["trackName"]), ("/publish", True, "Mine"))
        self.assertEqual(sent["plainLyrics"], "One\nTwo\nThree\nFour")
        self.assertEqual(sent["syncedLyrics"], "[00:01.00] One\n[00:03.00] Two\n"
                         "[00:05.00]\n[00:09.00] Three\n[00:12.00] Four")
        self.assertTrue((self.album / "Mine.lrc").read_text().startswith(rb.SHARED))
        self.assertIn("2 songs that you timed", run("\n\n").stdout)

    def test_failure_is_reported(self):
        self.make("Broken")
        result = self.run_cli("fetch")
        self.assertEqual(result.returncode, 1)
        self.assertIn("HTTP 400", result.stdout)

    def test_dry_run_writes_nothing(self):
        self.make("Timed")
        self.run_cli("fetch", "--dry-run")
        self.assertEqual(self.files(), set())

    def test_whole_album_with_cue_sheet(self):
        self.make("", artist="")
        (self.album / "Whole.cue").write_text(
            'PERFORMER "Band"\nTITLE "Album"\nFILE "Whole.wav" WAVE\n'
            '  TRACK 01 AUDIO\n    TITLE "Unknown"\n    INDEX 01 00:00:00\n'
            '  TRACK 02 AUDIO\n    TITLE "Timed"\n    INDEX 00 00:00:10\n'
            '    INDEX 01 00:00:15\n')
        (self.album / "untagged.flac").rename(self.album / "Whole.flac")
        result = self.run_cli("fetch")
        self.assertIn("1 of 2 songs timed", result.stdout)
        self.assertEqual((self.album / "Whole.lrc").read_text(),
                         rb.MADE_BY + "[00:00.00]\n[00:00.20]\n[00:00.70]First\n"
                         "[00:01.20]Second\n")

    def test_release_beyond_the_search_results(self):
        self.make("Common")
        self.run_cli("fetch")
        self.assertEqual(self.files(), {"Common.lrc"})
        self.assertEqual([h[0] for h in FakeLrclib.hits], ["/search", "/get"])

    def test_exclude(self):
        self.make("Timed")
        result = self.run_cli("fetch", "--exclude", "x")
        self.assertIn("1 songs", result.stdout)
        found = rb.find_songs([self.album.parent], ["album"])
        self.assertEqual(found, [])

    def test_embedded_lyrics_offline(self):
        for ext in ("mp3", "flac", "ogg", "m4a"):
            self.make(f"In {ext}", ext, lyrics=TIMED)
        self.run_cli("fetch", "--offline")
        self.assertEqual(self.files(), {f"In {e}.lrc" for e in
                                        ("mp3", "flac", "ogg", "m4a")})
        self.assertEqual(FakeLrclib.hits, [])

    def test_timed_lyrics_are_never_downgraded(self):
        self.make("Untimed")
        mine = self.album / "Untimed.lrc"
        mine.write_text("[00:01.00] mine\n")
        self.run_cli("fetch", "--force")
        self.assertEqual(self.files(), {"Untimed.lrc"})
        self.assertEqual(mine.read_text(), "[00:01.00] mine\n")

    def test_upgrade(self):
        self.make("Timed")
        (self.album / "Timed.txt").write_text("First\n")
        self.run_cli("fetch")
        self.assertEqual(self.files(), {"Timed.txt"})
        self.run_cli("fetch", "--upgrade")
        self.assertIn("Timed.lrc", self.files())


if __name__ == "__main__":
    unittest.main()
