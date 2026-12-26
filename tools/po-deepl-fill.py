#!/usr/bin/env python3
"""Fill untranslated entries in po/*.po using the DeepL API.

Only touches entries whose msgstr is empty; existing (human) translations are
left alone.  GTK mnemonics and trailing punctuation are stripped before the
text is sent and restored afterwards, using the convention already present in
each catalogue: CJK locales get the "translated(_X)" form, everyone else gets
an inline underscore.

Usage:  DEEPL_AUTH_KEY=xxx tools/po-deepl-fill.py [lang ...]
        tools/po-deepl-fill.py --list-languages
"""

import json
import os
import re
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

# uGet locale -> DeepL target code.  Locales absent here are not offered by
# DeepL and are skipped.
DEEPL_TARGET = {
    "ar": "AR", "be": "BE", "bg": "BG", "bn_BD": "BN", "ca": "CA", "cs": "CS",
    "da": "DA", "de": "DE", "es": "ES", "fa": "FA", "fr": "FR", "hr": "HR",
    "hu": "HU", "id": "ID", "it": "IT", "ja": "JA", "ka_GE": "KA", "kk": "KK",
    "lt": "LT", "pl": "PL", "pt_BR": "PT-BR", "ru": "RU", "sk_SK": "SK",
    "sr": "SR", "sr@latin": "SR", "sv": "SV", "tr": "TR", "uk": "UK",
    "uz@Latn": "UZ", "vi": "VI", "zh_CN": "ZH-HANS", "zh_TW": "ZH-HANT",
}

# DeepL returns Serbian in Cyrillic only; sr@latin needs transliterating.
SR_LATIN = [
    ("Љ", "Lj"), ("Њ", "Nj"), ("Џ", "Dž"), ("љ", "lj"), ("њ", "nj"),
    ("џ", "dž"), ("А", "A"), ("Б", "B"), ("В", "V"), ("Г", "G"), ("Д", "D"),
    ("Ђ", "Đ"), ("Е", "E"), ("Ж", "Ž"), ("З", "Z"), ("И", "I"), ("Ј", "J"),
    ("К", "K"), ("Л", "L"), ("М", "M"), ("Н", "N"), ("О", "O"), ("П", "P"),
    ("Р", "R"), ("С", "S"), ("Т", "T"), ("Ћ", "Ć"), ("У", "U"), ("Ф", "F"),
    ("Х", "H"), ("Ц", "C"), ("Ч", "Č"), ("Ш", "Š"), ("а", "a"), ("б", "b"),
    ("в", "v"), ("г", "g"), ("д", "d"), ("ђ", "đ"), ("е", "e"), ("ж", "ž"),
    ("з", "z"), ("и", "i"), ("ј", "j"), ("к", "k"), ("л", "l"), ("м", "m"),
    ("н", "n"), ("о", "o"), ("п", "p"), ("р", "r"), ("с", "s"), ("т", "t"),
    ("ћ", "ć"), ("у", "u"), ("ф", "f"), ("х", "h"), ("ц", "c"), ("ч", "č"),
    ("ш", "š"),
]


def to_serbian_latin(text):
    for cyr, lat in SR_LATIN:
        text = text.replace(cyr, lat)
    return text

# Locales that mark accelerators as "translated(_X)" rather than inline "_".
PAREN_MNEMONIC = {"ja", "zh_CN", "zh_TW"}

BATCH = 40

# msgids that must never be machine-translated: gettext metadata, and strings
# with no natural-language content for DeepL to work on.
SKIP_MSGID = {"translator-credits", "%"}

# Passed to DeepL as untranslated context so short UI labels are not read as
# prose.  Without it "New Batch Sequence" comes back as a manufacturing batch.
CONTEXT = ("User interface strings for uGet, a download manager. Short button, "
           "menu and column labels. Translate as an application would label "
           "them, not as prose sentences.")

# Labels that DeepL cannot tell apart without help, and that must not collapse
# onto each other in the finished catalogue.  "Move Up" moves one position,
# "Move Top" goes all the way; "Quit" leaves the application while "Shutdown"
# and "Turn off" power the machine down at the end of a schedule.
PER_STRING_CONTEXT = {
    "Move Up": "Toolbar tooltip.",
    "Move Down": "Toolbar tooltip.",
    "Move Top": "Toolbar tooltip.",
    "Move Bottom": "Toolbar tooltip.",
    "Move to Top": "Menu item acting on the selected download.",
    "Move to Bottom": "Menu item acting on the selected download.",
    "Quit": "Menu item that closes the uGet application. It does not power off "
            "the computer.",
    "Shutdown": "One of the actions uGet can perform once every download has "
                "finished, alongside Hibernate, Suspend and Reboot. It powers "
                "the computer off.",
    "Turn off": "A scheduler state, shown next to the states Normal and Limited "
                "speed. During an hour marked this way uGet stops all tasks and "
                "downloads nothing. It does NOT power the computer off.",
    "Best": "The first entry of a quality drop-down whose other entries are "
            "2160p, 1440p, 1080p and mp4, webm, mkv. It means the highest "
            "quality available. It is NOT the closing greeting of a letter.",
    "Remember": "A menu toggle. Checking it makes uGet remember the "
                "after-download action the user picked and reuse it next time. "
                "It is not an instruction to the user to remember something.",
    "Num": "One of three batch-sequence types offered together: None, Num, "
           "Char. This one numbers the generated URLs with digits.",
    "Char": "One of three batch-sequence types offered together: None, Num, "
            "Char. This one labels the generated URLs with letters.",
    "Limits": "Heading (plural noun) above speed limits and the maximum number "
              "of downloads.",
    "Request": "Heading (noun) above the options of the HTTP request: referrer, "
               "user agent, cookie file and POST data.",
    "Format": "Heading (noun) above the resolution and file format of videos.",
    "Type": "Label (noun) of a drop-down that selects the type of proxy: HTTP, "
            "SOCKS4 or SOCKS5.",
    "Preview": "Heading (noun) above the list of links that will be added.",
    "Progress": "Column title (noun) above the progress bars of downloads.",
    "Downloads": "Heading (plural noun) above the settings about downloads.",
    "New downloads": "Tab title (plural noun) in the settings of a category. "
                     "The options on it are used for downloads that are added "
                     "to the category later.",
    "No downloads": "Shown in the middle of the window when the list of "
                    "downloads is empty.",
    "File types": "Label (plural noun) of a list of file name extensions.",
    "Command": "Label (noun) of a text field that contains a shell command.",
    "Command after an error": "Label of a text field that contains a shell "
                              "command. It is run if a download failed.",
    "_Link": "Label (noun) of a text field that contains a web address.",
    "File _name": "Label (noun) of a text field.",
    "_Connections": "Label (plural noun). The number of network connections "
                    "used by one download.",
    "_Start right away": "Label of a switch. If it is on, the new download "
                         "starts as soon as it is added.",
    "Turn off to add it paused": "Hint below the switch 'Start right away'. If "
                                 "the user turns the switch off, the download "
                                 "is added to the list in paused state.",
    "Same as on the server": "Hint in the empty field 'File name'. The file "
                             "keeps the name it has on the server.",
    "Others wait in the queue": "Hint below 'Active downloads'. Downloads over "
                                "this number wait in the queue.",
    "The oldest ones are removed from the list":
            "Hint below the maximum number of finished downloads. The oldest "
            "downloads are removed.",
    "Same as '--quiet'": "Hint below a switch. '--quiet' is a command-line "
                         "option and must not be changed.",
    "Secret token": "Label of a password field for the aria2 server.",
    "_Quit": "Button that closes the uGet application. It does not power off "
             "the computer.",
    "_Delete": "Button in a question about deleting downloads.",
    "Applies to pasted links": "Hint below 'Choose the best format "
                               "automatically'. This is about links pasted into "
                               "the window of a new download.",
    "Start in the tray": "Label of a switch. When uGet is started, it shows "
                         "only its icon in the system tray, not its window.",
    "uGet stays in the tray": "Hint. The icon of uGet stays in the system tray.",
    "Requires yt-dlp": "Hint. yt-dlp is the name of a program.",
    "uGet %s is available": "Message about a new version of the application. %s "
                            "is the version number.",
    "_Skip This Version": "Button (verb). The user does not want to install "
                          "this version of the application.",
    "Torrents need aria2": "Title of a question. aria2 is the name of a program "
                           "that is not installed.",
    "Torrents and Metalink files always use aria2":
            "Hint below the order of plug-ins. uGet uses the program aria2 for "
            "these files. Metalink is the name of a file format.",
    "_Start aria2 automatically": "Label of a switch. uGet starts the program "
                                  "aria2 when it is needed.",
    "Install aria2": "Label of a row that shows a command. The command installs "
                     "the program aria2.",
    "Close": "Tooltip (verb) of the button that closes a message.",
    "Updates": "Heading (plural noun) in the settings, about new versions of the "
               "application.",
    "Check for new _versions": "Label of a switch. The application looks for new "
                               "versions of itself.",
    "Once a day. It sends no information about you or your computer":
            "Hint below the switch 'Check for new versions'. 'It' is the check.",
    "Select quality": "Title of a window that lists the qualities of a video: "
                      "2160p, 1080p, 720p.",
    "Video": "Heading (noun) above the list of video qualities.",
    "Sound only": "Heading in a list of video qualities. The user gets only "
                  "the sound of the video, without the picture.",
    "Recommended": "Small label next to one of the video qualities.",
    "Best quality": "Hint next to an audio format. It has the best sound "
                    "quality.",
    "All formats": "Button that shows the complete list of video formats.",
    "Fewer formats": "Button that shows the short list of video formats again.",
    "High quality needs ffmpeg": "Title of a question. ffmpeg is the name of a "
                                 "program that is not installed. Videos in high "
                                 "quality can't be downloaded without it.",
    "Download _Anyway": "Button (verb). The video is downloaded in low quality.",
    "Programs": "Heading (plural noun) above the paths of two computer "
                "programs, yt-dlp and ffmpeg.",
    "Install both programs": "Label of a row that shows a command. The command "
                             "installs yt-dlp and ffmpeg.",
    "Run this command in a terminal": "Hint below 'Install both programs'.",
    "This video needs yt-dlp": "Title of a question. yt-dlp is the name of a "
                               "program that is not installed.",
    "Open _Settings": "Button that opens the settings of uGet.",
    "Get yt-dlp": "Text of a link to the website where the program yt-dlp can "
                  "be downloaded.",
    "Select yt-dlp": "Title of a file dialog where the user selects the file "
                     "of the program yt-dlp.",
}

# Where the msgid is too terse for any amount of context to disambiguate, hand
# DeepL a fuller English sentence instead.  All four are toolbar tooltips, so a
# phrase rather than a clipped label is what belongs there anyway.
SOURCE_OVERRIDE = {
    "Move Up": "Move up one position",
    "Move Down": "Move down one position",
    "Move Top": "Move to the very top of the list",
    "Move Bottom": "Move to the very bottom of the list",
    # bare "Best" is read as the sign-off of a letter, "Remember" as an
    # instruction to the reader
    "Best": "Best available",
    "Remember": "Remember this choice",
    "Num": "Number",
    "Char": "Character",
    # labels of switches. Verbs are read as orders to the user, so use nouns.
    "_Start right away": "_Immediate start",
    "Turn off to add it paused":
            "If this is off, the download is added as paused",
    "_Add links without asking": "_Automatic addition of copied links",
    "Add downloads without asking": "Automatic addition of downloads",
    "_Include links of video pages": "_Links to video pages as well",
    "_Find videos in web pages": "_Video search on web pages",
    "_Choose the best format automatically":
            "_Automatic selection of the best format",
    "_Save downloads and settings regularly":
            "_Regular saving of downloads and settings",
    "Do not check the server certificate":
            "No verification of the server certificate",
    "More connections can be faster":
            "More connections can increase the download speed",
    "Failed to save settings and downloads in this folder:":
            "The settings and downloads could not be saved to this folder:",
    "Active downloads will stop and continue the next time you start uGet.":
            "Active downloads will be stopped. They will continue the next "
            "time uGet is started.",
    "Matching downloads are added to this category. Separate the values with "
    "';'.":
            "Downloads that match these values are added to this category. "
            "Separate multiple values with a semicolon (;).",
}


def api_base(key):
    return "https://api-free.deepl.com" if key.endswith(":fx") else "https://api.deepl.com"


def call(key, path, params, attempts=8):
    url = api_base(key) + path
    data = urllib.parse.urlencode(params, doseq=True).encode()
    for n in range(attempts):
        req = urllib.request.Request(
            url, data=data,
            headers={"Authorization": "DeepL-Auth-Key " + key,
                     "Content-Type": "application/x-www-form-urlencoded"})
        try:
            with urllib.request.urlopen(req, timeout=60) as r:
                return json.loads(r.read().decode())
        except urllib.error.HTTPError as e:
            # 429 is DeepL throttling, 5xx is transient; anything else is ours
            if e.code not in (429, 500, 502, 503, 529) or n == attempts - 1:
                raise
            time.sleep(2 ** n)
    raise RuntimeError("unreachable")


def split_mnemonic(s):
    """'_Cancel' -> ('Cancel', 'C');  'New _Torrent...' -> ('New Torrent...', 'T')"""
    m = re.search(r"(?<!_)_(?!_)(\w)", s)
    letter = m.group(1) if m else None
    return re.sub(r"(?<!_)_(?!_)", "", s).replace("__", "_"), letter


def restore_mnemonic(text, letter, lang):
    if not letter:
        return text
    if lang in PAREN_MNEMONIC:
        return "%s(_%s)" % (text.rstrip(), letter.upper())
    # keep the original accelerator key if it starts a word in the translation
    for m in re.finditer(r"\b\w", text):
        if m.group(0).lower() == letter.lower():
            return text[:m.start()] + "_" + text[m.start():]
    # otherwise accelerate the first word; never place it mid-word
    m = re.search(r"\w", text)
    return text[:m.start()] + "_" + text[m.start():] if m else text


# A trailing ellipsis/colon, or a literal HTML tag name such as the "<A>" in
# "Link <A>", which must reach the catalogue untouched.
TRAIL = re.compile(r"(\s*(?:\.\.\.|\u2026|:|<[A-Za-z]+>))\s*$")


def split_trailing(s):
    m = TRAIL.search(s)
    if not m:
        return s, ""
    tail = m.group(1)
    # keep exactly one space in front of a tag, none in front of punctuation
    return s[:m.start()], (" " + tail.strip() if "<" in tail else tail)


def unescape(s):
    return s.replace('\\"', '"').replace("\\n", "\n").replace("\\t", "\t").replace("\\\\", "\\")


def escape(s):
    return s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\t", "\\t")


def fill(path, lang, key, target, force=frozenset()):
    lines = open(path, encoding="utf-8").read().split("\n")
    todo = []          # (first_line, last_line, source_text, mnemonic, trailing)
    i = 0
    while i < len(lines):
        if not lines[i].startswith("msgid "):
            i += 1
            continue
        # msgid, possibly continued over following bare-string lines
        gid = re.findall(r'"((?:[^"\\]|\\.)*)"', lines[i])[0]
        j = i + 1
        while j < len(lines) and lines[j].startswith('"'):
            gid += re.findall(r'"((?:[^"\\]|\\.)*)"', lines[j])[0]
            j += 1
        if j >= len(lines) or not lines[j].startswith("msgstr "):
            i = j
            continue
        # msgstr, likewise
        gstr = re.findall(r'"((?:[^"\\]|\\.)*)"', lines[j])[0]
        k = j + 1
        while k < len(lines) and lines[k].startswith('"'):
            gstr += re.findall(r'"((?:[^"\\]|\\.)*)"', lines[k])[0]
            k += 1
        src = unescape(gid)
        wanted = (not gstr) or (src in force)
        if gid and wanted and src not in SKIP_MSGID:
            body, letter = split_mnemonic(SOURCE_OVERRIDE.get(src, src))
            body, trail = split_trailing(body)
            todo.append((j, k, body, letter, trail, PER_STRING_CONTEXT.get(src)))
        i = k
    if not todo:
        print("%-9s nothing to do" % lang)
        return 0

    # strings carrying their own disambiguating context cannot share a request
    generic = [t for t in todo if t[5] is None]
    batches = [(CONTEXT, generic[o:o + BATCH]) for o in range(0, len(generic), BATCH)]
    batches += [(t[5], [t]) for t in todo if t[5] is not None]

    done = 0
    edits = {}         # first_line -> (last_line, replacement lines)
    for ctx, chunk in batches:
        params = {
            "text": [c[2] for c in chunk],
            "source_lang": "EN",
            "target_lang": target,
            "preserve_formatting": "1",
            "context": CONTEXT + " " + ctx if ctx is not CONTEXT else CONTEXT,
        }
        try:
            res = call(key, "/v2/translate", params)
        except urllib.error.HTTPError as e:
            print("%-9s HTTP %s: %s" % (lang, e.code, e.read().decode()[:200]))
            break          # keep what was translated so far
        for (first, last, _src, letter, trail, _c), tr in zip(chunk, res["translations"]):
            out = tr["text"].strip()
            if lang == "sr@latin":
                out = to_serbian_latin(out)
            out = restore_mnemonic(out, letter, lang)
            if trail:
                # DeepL rounds a stripped fragment off into a sentence; drop the
                # punctuation it added so we do not end up with "... ..." or ".:"
                out = re.sub(r"[.:。،؟：]+\s*$", "", out)
            out += trail
            edits[first] = (last, ['msgstr "%s"' % escape(out)])
            done += 1

    # apply back to front so earlier line numbers stay valid
    for first in sorted(edits, reverse=True):
        last, repl = edits[first]
        lines[first:last] = repl
    open(path, "w", encoding="utf-8").write("\n".join(lines))
    print("%-9s filled %d" % (lang, done))
    return done


def main():
    key = os.environ.get("DEEPL_AUTH_KEY", "").strip()
    if not key:
        sys.exit("DEEPL_AUTH_KEY is not set")

    if "--list-languages" in sys.argv:
        req = urllib.request.Request(
            api_base(key) + "/v2/languages?type=target",
            headers={"Authorization": "DeepL-Auth-Key " + key})
        with urllib.request.urlopen(req, timeout=30) as r:
            langs = json.loads(r.read().decode())
        codes = sorted(x["language"] for x in langs)
        print("DeepL targets:", " ".join(codes))
        mapped = {v for v in DEEPL_TARGET.values()}
        print("mapped but unsupported:", sorted(mapped - set(codes)) or "none")
        return

    wanted = [a for a in sys.argv[1:] if not a.startswith("-")]
    # --redo re-translates the ambiguous labels even where they are filled
    force = frozenset(PER_STRING_CONTEXT) | frozenset(SOURCE_OVERRIDE) \
        if "--redo" in sys.argv else frozenset()
    total = 0
    for lang, target in sorted(DEEPL_TARGET.items()):
        if wanted and lang not in wanted:
            continue
        p = os.path.join("po", lang + ".po")
        if os.path.exists(p):
            total += fill(p, lang, key, target, force)
    print("total filled:", total)


if __name__ == "__main__":
    main()
