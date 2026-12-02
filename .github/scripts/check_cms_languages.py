#!/usr/bin/env python3
"""
Check that libkiwix recognizes every ISO639-3 language code used in ZIM
`Language` metadata, as published by the openZIM CMS.

libkiwix resolves a language code to a human readable name in
src/tools/languageTools.cpp, using:
  1. a manually maintained map of codes not covered by ICU, and
  2. the ISO languages known by ICU (converted to their ISO639-3 code).

This script rebuilds that same set of known codes (parsing the manual map
from the C++ source and querying ICU through PyICU), fetches the list of codes
used by the CMS, and exits with a non-zero status if any CMS code is unknown
to libkiwix.

See https://github.com/kiwix/libkiwix/issues/1206
"""

import argparse
import json
import re
import sys
import urllib.request
from pathlib import Path

CMS_LANGUAGES_URL = "https://api.cms.openzim.org/v1/books/languages"
DEFAULT_SOURCE = (
    Path(__file__).resolve().parents[2] / "src" / "tools" / "languageTools.cpp"
)

# Codes which libkiwix deliberately does not resolve to a language name
# (see fillLanguagesMap() in languageTools.cpp).
EXCLUDED_CODES = {"mul"}


def fetch_cms_languages(url):
    request = urllib.request.Request(url, headers={"Accept": "application/json"})
    with urllib.request.urlopen(request, timeout=60) as response:
        data = json.load(response)
    languages = data.get("languages")
    if not isinstance(languages, list):
        raise ValueError(f"Unexpected response from {url}: {data!r}")
    return {code.strip() for code in languages if code and code.strip()}


def manual_languages(source_path):
    """Return the codes of the hard-coded `iso639_3` map in languageTools.cpp."""
    source = Path(source_path).read_text(encoding="utf-8")
    match = re.search(
        r"std::map<std::string,\s*std::string>\s+iso639_3\s*=\s*\{(.*?)\n\};",
        source,
        re.DOTALL,
    )
    if not match:
        raise ValueError(f"Could not find the iso639_3 map in {source_path}")
    body = match.group(1)
    return set(re.findall(r'^\s*\{\s*"([^"]*)"\s*,', body, re.MULTILINE)) - {""}


def icu_languages():
    """Return the ISO639-3 codes libkiwix gets from ICU."""
    import icu  # PyICU

    codes = set()
    for lang in icu.Locale.getISOLanguages():
        iso3 = icu.Locale(lang).getISO3Language()
        if iso3:
            codes.add(iso3)
    return codes


def main():
    parser = argparse.ArgumentParser(description=__doc__.strip().splitlines()[0])
    parser.add_argument("--cms-url", default=CMS_LANGUAGES_URL)
    parser.add_argument("--source", default=str(DEFAULT_SOURCE))
    args = parser.parse_args()

    import icu

    cms = fetch_cms_languages(args.cms_url)
    manual = manual_languages(args.source)
    from_icu = icu_languages()
    known = (manual | from_icu) - EXCLUDED_CODES

    print(f"ICU version: {icu.ICU_VERSION}")
    print(f"CMS languages: {len(cms)}")
    print(f"libkiwix languages: {len(known)} "
          f"({len(manual)} manual, {len(from_icu)} from ICU)")

    unknown = sorted(cms - known)
    if unknown:
        print(f"\n{len(unknown)} language code(s) used by the CMS are not "
              "recognized by libkiwix:")
        for code in unknown:
            print(f"  - {code}")
        print("\nAdd them to the iso639_3 map in src/tools/languageTools.cpp.")
        return 1

    print("\nAll CMS language codes are recognized by libkiwix.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
