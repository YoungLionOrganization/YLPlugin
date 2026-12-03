# SPDX-FileCopyrightText: 2026 Cavanshirpro
# SPDX-License-Identifier: LGPL-3.0-only

"""Minimal lazy front page: no code execution, HTML renderer or implicit network I/O."""
import argparse
from pathlib import Path
import unicodedata
from ylplugin import Library


def safe_text(text: str) -> str:
    # Never pass terminal escape or Unicode formatting controls through to the UI.
    return "".join(ch if ch in "\n\t" or unicodedata.category(ch) not in {"Cc", "Cf"}
                   else f"\\u{ord(ch):04x}" for ch in text)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("--library", help="Explicit native SDK path for source builds")
    parser.add_argument("--view", help="Open exactly one declared asset ID")
    parser.add_argument("--icon-output", type=Path, help="Explicit NEW destination for an icon")
    args = parser.parse_args()
    if args.icon_output and not args.view:
        parser.error("--icon-output requires --view")
    with Library(args.library).presentation(args.package) as source:
        print("Publisher: UNVERIFIED")
        catalog = source.catalog["catalog"]
        if catalog is None:
            print("No presentation catalog declared.")
            return
        if not args.view:
            for asset in catalog["assets"]:
                print(f"{asset['id']}: {asset['role']} ({asset['media_type']}, {asset['length']} bytes)")
            print("Open an individual view with --view ID.")
            return
        asset = next((item for item in catalog["assets"] if item["id"] == args.view), None)
        if asset is None:
            parser.error("unknown asset ID")
        if asset["role"] == "icon":
            if args.icon_output is None:
                parser.error("an icon requires an explicit --icon-output NEW_FILE")
            data = source.read(asset["id"])
            with args.icon_output.open("xb") as output:
                output.write(data)
            print("Icon bytes exported after hash and format-signature checks; not decoded.")
        else:
            if args.icon_output is not None:
                parser.error("--icon-output is only for icons")
            data = source.read(asset["id"])
            print(safe_text(data.decode("utf-8")))


if __name__ == "__main__":
    main()
