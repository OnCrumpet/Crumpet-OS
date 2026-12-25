# The first setup writes down which country was chosen, as the locale can be that of another one.
country() { [ "$(tee /dev/stderr < /var/lib/crumpet-os/settings/setup/country)" = "CA fr_CA.UTF-8" ]; }
check "the country that was chosen is kept" country
