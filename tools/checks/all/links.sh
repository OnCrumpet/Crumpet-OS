# With nobody named for them, a shop's link in Crumpet Market opened a list of all programs.
named() { person gio mime "$1" | tee /dev/stderr | head -1 | grep -q 'io\.github\.oncrumpet\.browser\.desktop$'; }
check "Crumpet Browser is named for links" named x-scheme-handler/https
check "and for those without encryption" named x-scheme-handler/http
