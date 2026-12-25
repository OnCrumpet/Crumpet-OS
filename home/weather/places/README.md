# The list of towns

76,173 towns and 3,741 regions from [GeoNames](https://www.geonames.org/), under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The app names the source in its settings.

| File | One line is |
|---|---|
| `towns.tsv` | Name, name in the town's own language if it is another, country, line in `regions.tsv`, latitude, longitude, time zone. The largest first |
| `regions.tsv` | A name, such as Ontario |
| `names/LANGUAGE.tsv` | Line in `towns.tsv` (or `r` and the line in `regions.tsv`), and the name in this language where it is another |

Changed from the original: only places with people and what the app needs were kept, positions were rounded to two
decimals, and one name was chosen for each language. `make.py` does all of that. To renew the list, get
`allCountries.zip`, `alternateNamesV2.zip`, `admin1CodesASCII.txt` and `countryInfo.txt` from
<https://download.geonames.org/export/dump/> and follow what `make.py` says at its top.

This one was made from the files of 1 October 2026.
