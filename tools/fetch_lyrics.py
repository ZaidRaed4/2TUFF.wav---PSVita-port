#!/usr/bin/env python3
import argparse
import json
import os
import sys
import time
import urllib.parse
import urllib.request

API = "https://lrclib.net/api"
UA  = "2TUFFwav-lyrics/1.0 (homebrew music player)"


def read_tags(path):
    try:
        from mutagen import File as MutagenFile
    except ImportError:
        sys.exit("error: mutagen is required -> pip install mutagen")
    try:
        m = MutagenFile(path, easy=True)
    except Exception:
        return None
    if m is None:
        return None

    def first(key):
        v = m.get(key)
        return (v[0] if isinstance(v, list) and v else (v or "")) or ""

    artist = first("artist") or first("albumartist")
    title  = first("title") or os.path.splitext(os.path.basename(path))[0]
    album  = first("album")
    dur    = int(round(getattr(m.info, "length", 0))) if m.info else 0
    return artist.strip(), title.strip(), album.strip(), dur


def http_get_json(url):
    req = urllib.request.Request(url, headers={"User-Agent": UA})
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return r.status, json.loads(r.read().decode("utf-8", "replace"))
    except urllib.error.HTTPError as e:
        return e.code, None
    except Exception as e:
        return 0, None


def lrclib_get(artist, title, album, dur):
    q = urllib.parse.urlencode({
        "artist_name": artist, "track_name": title,
        "album_name": album, "duration": dur,
    })
    status, data = http_get_json(f"{API}/get?{q}")
    if status == 200 and data and data.get("syncedLyrics"):
        return data["syncedLyrics"]
    q = urllib.parse.urlencode({"track_name": title, "artist_name": artist})
    status, data = http_get_json(f"{API}/search?{q}")
    if status == 200 and isinstance(data, list):
        best, best_d = None, 1e9
        for hit in data:
            if not hit.get("syncedLyrics"):
                continue
            d = abs(int(hit.get("duration", 0)) - dur) if dur else 0
            if d < best_d:
                best, best_d = hit["syncedLyrics"], d
        if best and (not dur or best_d <= 5):
            return best
    return None


def main():
    ap = argparse.ArgumentParser(description="Fetch .lrc files from LRCLIB.")
    ap.add_argument("root", help="MUSIC folder to scan for .mp3 files")
    ap.add_argument("--force", action="store_true",
                    help="overwrite existing .lrc files")
    ap.add_argument("--delay", type=float, default=0.3,
                    help="seconds between requests (be nice to LRCLIB)")
    args = ap.parse_args()

    if not os.path.isdir(args.root):
        sys.exit(f"error: not a folder: {args.root}")

    got = miss = skip = 0
    for dirpath, _, files in os.walk(args.root):
        for name in sorted(files):
            if not name.lower().endswith(".mp3"):
                continue
            mp3 = os.path.join(dirpath, name)
            lrc = os.path.splitext(mp3)[0] + ".lrc"
            rel = os.path.relpath(mp3, args.root)
            if os.path.exists(lrc) and not args.force:
                print(f"  skip  {rel}  (.lrc exists)")
                skip += 1
                continue

            tags = read_tags(mp3)
            if not tags or not tags[1]:
                print(f"  ----  {rel}  (no tags)")
                miss += 1
                continue
            artist, title, album, dur = tags
            lrc_text = lrclib_get(artist, title, album, dur)
            time.sleep(args.delay)
            if lrc_text:
                with open(lrc, "w", encoding="utf-8", newline="\n") as f:
                    f.write(lrc_text if lrc_text.endswith("\n") else lrc_text + "\n")
                print(f"  ok    {rel}  -> {os.path.basename(lrc)} [synced]")
                got += 1
            else:
                print(f"  none  {rel}  ({artist} - {title})")
                miss += 1

    print(f"\ndone: {got} written, {miss} not found, {skip} skipped")


if __name__ == "__main__":
    main()
