# Whoever passes an image on has to pass these on too.
check "the licences of what is ours are in the image" bash -c \
  'cd /usr/share/licenses/crumpet-os && grep -q "Apache License" LICENSE && grep -q "Crumpet OS" NOTICE &&
    test -s LICENCES.md && grep -q "GNU GENERAL PUBLIC LICENSE" upscaler/LICENSE'
