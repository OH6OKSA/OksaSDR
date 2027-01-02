#!/usr/bin/env python3
"""speech-pack-list.py WORKDIR > mobile/src/SpeechPackList.inc

The languages of the live translation (roadmap 585) with their files: every
file is fetched from its maker once, its size and SHA-256 (packed and
unpacked) written into the table the app checks its downloads against. Run
when the makers' models change; WORKDIR keeps the numbers between runs.
"""
import gzip, hashlib, json, os, sys, urllib.request

HUB = "TelegramMessenger/TinyASR"
REV = "0b8ad96c026b90e3d47e20fa2b3d7b0c87a68239"   # Apache 2.0 since 2026-12-29
MODELS = "https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/db/models.json"
# code, name, recogniser, translation direction
LANGUAGES = [
    ("af", "Afrikaans", "nl-sv-no-da-is-af", "af"), ("ar", "Arabic", "ar", "ar"),
    ("bg", "Bulgarian", "bg-sr-hr-bs-sl-mk", "bg"), ("zh", "Chinese", "zh", "zh"),
    ("hr", "Croatian", "bg-sr-hr-bs-sl-mk", "hbs"), ("cs", "Czech", "pl-cs-sk", "cs"),
    ("da", "Danish", "nl-sv-no-da-is-af", "da"), ("nl", "Dutch", "nl-sv-no-da-is-af", "nl"),
    ("et", "Estonian", "hu-fi-et", "et"), ("fr", "French", "fr-de", "fr"),
    ("de", "German", "fr-de", "de"), ("el", "Greek", "el", "el"),
    ("he", "Hebrew", "he", "he"), ("hi", "Hindi", "hi-mr-ur", "hi"),
    ("hu", "Hungarian", "hu-fi-et", "hu"), ("id", "Indonesian", "id-ms", "id"),
    ("it", "Italian", "en-es-it-pt", "it"), ("ja", "Japanese", "ja", "ja"),
    ("ko", "Korean", "ko", "ko"), ("lv", "Latvian", "lt-lv", "lv"),
    ("lt", "Lithuanian", "lt-lv", "lt"), ("no", "Norwegian", "nl-sv-no-da-is-af", "no"),
    ("fa", "Persian", "fa", "fa"), ("pl", "Polish", "pl-cs-sk", "pl"),
    ("pt", "Portuguese", "en-es-it-pt", "pt"), ("ro", "Romanian", "ro-sq", "ro"),
    ("ru", "Russian", "en-ru-uk", "ru"), ("sr", "Serbian", "bg-sr-hr-bs-sl-mk", "hbs"),
    ("sk", "Slovak", "pl-cs-sk", "sk"), ("sl", "Slovenian", "bg-sr-hr-bs-sl-mk", "sl"),
    ("es", "Spanish", "en-es-it-pt", "es"), ("sv", "Swedish", "nl-sv-no-da-is-af", "sv"),
    ("th", "Thai", "th-lo", "th"), ("tr", "Turkish", "tr-az", "tr"),
    ("uk", "Ukrainian", "en-ru-uk", "uk"), ("vi", "Vietnamese", "vi", "vi"),
]


def main():
    keep = os.path.join(sys.argv[1], "speech-files.json")
    known = json.load(open(keep)) if os.path.exists(keep) else {}

    def info(url):
        if url not in known:
            raw = urllib.request.urlopen(url, timeout=180).read()
            un = gzip.decompress(raw)
            known[url] = [len(raw), hashlib.sha256(raw).hexdigest(), len(un), hashlib.sha256(un).hexdigest()]
            json.dump(known, open(keep, "w"), indent=1)
            print(url.split("/")[-1], known[url][0], file=sys.stderr)
        return known[url]

    listing = json.load(urllib.request.urlopen(MODELS, timeout=60))
    files, rows = {}, []

    def add(name, url, unpacked=None):
        i = info(url)
        assert unpacked in (None, i[3]), name
        files[name] = (url, *i)
        return name

    hub = f"https://huggingface.co/{HUB}/resolve/{REV}/models/"
    add("vad.onnx", hub + "silero_vad.onnx.gz")
    for code, name, asr, mt in LANGUAGES:
        mine = [add(f"asr-{asr}.tzf", f"{hub}{asr}.tzf.gz")]
        found = [e for e in listing["models"][mt + "-en"] if (e["releaseStatus"] or "") in ("Release", "Release Android")]
        e = min(found, key=lambda e: ["base-memory", "tiny"].index(e["architecture"]))
        for part, end in (("model", "bin"), ("vocab", "spm"), ("srcVocab", "spm"), ("trgVocab", "en.spm")):
            if part in e["files"]:
                f = e["files"][part]
                mine.append(add(f"mt-{mt}.{end}", listing["baseUrl"] + "/" + f["path"], f.get("uncompressedHash")))
        rows.append((code, name, mine + [None] * (4 - len(mine))))
    print("// Written by mobile/tools/speech-pack-list.py; not edited by hand. Above each\n"
          "// file, where its maker has it: the app fetches it from its own address\n"
          "// (SpeechPacks.cpp), under the name here and .gz.")
    print("constexpr PackFile kFiles[] = {")
    for n, (url, packed, psha, size, sha) in files.items():
        print(f'    // {url}\n    {{"{n}",\n     {packed}, "{psha}",\n     {size}, "{sha}"}},')
    print("};\n\nconstexpr Language kLanguages[] = {")
    for code, name, mine in rows:
        print(f'    {{"{code}", "{name}", {{{", ".join("nullptr" if m is None else chr(34) + m + chr(34) for m in mine)}}}}},')
    print("};")


main()
