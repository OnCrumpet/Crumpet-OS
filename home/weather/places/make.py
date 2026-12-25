#!/usr/bin/env python3
"""Makes the list of towns from GeoNames: make.py FOLDER, with allCountries.zip,
alternateNamesV2.zip, admin1CodesASCII.txt and countryInfo.txt of https://download.geonames.org/export/dump/
in it. The files it writes are here, beside this program, and README.md says what is in them."""
import collections, io, pathlib, sys, zipfile

LANGUAGES = "ar de en es fr hi it ja ko pt ru zh".split()
SMALLEST = 5000  # people, unless it is the seat of a region or a district
SEATS = {"PPLC", "PPLA", "PPLA2", "PPLG"}
NO_TOWN = {"PPLX", "PPLQ", "PPLH", "PPLW", "PPLCH"}  # a part of one, or not there any more
source, here = pathlib.Path(sys.argv[1]), pathlib.Path(__file__).resolve().parent


def lines(archive, name):
    with zipfile.ZipFile(source / archive) as file, file.open(name) as raw:
        for line in io.TextIOWrapper(raw, "utf-8", newline="\n"):
            yield line.rstrip("\n").split("\t")


regions = {}  # "CA.08": (GeoNames' number, name)
for line in (source / "admin1CodesASCII.txt").read_text("utf-8").splitlines():
    code, name, _, number = line.split("\t")
    regions[code] = (number, name)
spoken = {}  # what they speak there most
for line in (source / "countryInfo.txt").read_text("utf-8").splitlines():
    if line and line[0] != "#":
        part = line.split("\t")
        spoken[part[0]] = part[15].split(",")[0].split("-")[0]

towns = []
for t in lines("allCountries.zip", "allCountries.txt"):
    people = int(t[14] or 0)
    if t[6] == "P" and t[7] not in NO_TOWN and t[8] and t[17] and (people >= SMALLEST or t[7] in SEATS):
        towns.append((people, int(t[0]), t[1], t[8], f"{t[8]}.{t[10]}", float(t[4]), float(t[5]), t[17]))
towns.sort(key=lambda t: (-t[0], t[1]))
known = {str(t[1]): t[3] for t in towns}
regions = {code: region for code, region in regions.items() if code in {t[4] for t in towns}}
known.update((number, None) for number, _ in regions.values())

# The best name in each language: the one marked as preferred, else the first, never a nickname,
# an old one or an abbreviation.
names = collections.defaultdict(dict)
for n in lines("alternateNamesV2.zip", "alternateNamesV2.txt"):
    if n[1] not in known:
        continue
    language = "zh" if n[2] in ("zh-CN", "zh-Hans") else n[2]
    if language not in LANGUAGES and language != spoken.get(known[n[1]]):
        continue
    if n[5] == "1" and n[4] != "1" or n[6] == "1" or n[7] == "1" or "\t" in n[3]:
        continue
    rank = (n[4] == "1", n[2] != "zh", n[5] != "1")
    if language not in names[n[1]] or rank > names[n[1]][language][0]:
        names[n[1]][language] = (rank, n[3].strip())


def called(number, language):
    return names[str(number)].get(language, (0, ""))[1]


codes = sorted(regions)
with open(here / "towns.tsv", "w", encoding="utf-8", newline="\n") as file:
    for people, number, name, country, region, lat, lon, zone in towns:
        own = called(number, spoken.get(country))
        # Two decimals are about a kilometre, enough for the weather. No more ever leaves the device.
        print(name, own if own != name else "", country, codes.index(region) if region in regions else "", f"{lat:.2f}", f"{lon:.2f}", zone, sep="\t", file=file)
(here / "regions.tsv").write_text("".join(regions[code][1] + "\n" for code in codes), "utf-8")
(here / "names").mkdir(exist_ok=True)
for language in LANGUAGES:
    with open(here / "names" / f"{language}.tsv", "w", encoding="utf-8", newline="\n") as file:
        for at, code in enumerate(codes):
            if (name := called(regions[code][0], language)) and name != regions[code][1]:
                print(f"r{at}", name, sep="\t", file=file)
        for at, town in enumerate(towns):
            if (name := called(town[1], language)) and name != town[2]:
                print(at, name, sep="\t", file=file)
print(len(towns), "towns,", len(codes), "regions")
