# A child's website: Crumpet Browser on one page, with a folder of its own. The page here stands in for the real one,
# which needs the internet.
place=$(mktemp -d) && chmod 755 "$place"
echo '<title>Cartoons here</title><h1>Cartoons</h1>' > "$place/index.html"
as_user --unit=try-cartoons python3 -m http.server 8017 --bind 127.0.0.1 --directory "$place"
serves() { curl -fsS --noproxy '*' http://127.0.0.1:8017/ | grep -q Cartoons; }
check "there is a website for children" wait_for 30 serves
as_user --unit=try-only /usr/lib/crumpet-home/one-site tried http://127.0.0.1:8017/ "Only this one"
check "it opens in a window" wait_for 90 has_window "Cartoons here"
# How the home screen tells this window from the grown-ups' browser (decide::siteOf): the unit is no help, as the
# browser leaves it, and it writes its command anew.
known() { pgrep -a -u crumpet crumpet | tee /dev/stderr | grep -v -- --type= | grep -qE -- ' --user-data-dir=/[^ ]*/crumpet-only-tried( |$)'; }
check "the home screen can tell whose it is" known
echo "CHECK shot cartoons"; sleep 8
only_gone() { ! pgrep -u crumpet -f crumpet-only-tried; }
pkill -u crumpet -f crumpet-only-tried
check "it is gone when it is closed" wait_for 30 only_gone
systemctl --machine=crumpet@.host --user stop try-cartoons
rm -rf "$place" /var/home/crumpet/.config/crumpet-only-tried
