# With nobody named for them, a shop's link in Crumpet Market opened a list of all programs.
opens() { person gio mime "$1" | tee /dev/stderr | head -1 | grep -q 'io\.github\.oncrumpet\.browser\.desktop$'; }
check "links open in Crumpet Browser" opens x-scheme-handler/https
check "links without encryption too" opens x-scheme-handler/http
check "saved web pages too" opens text/html
