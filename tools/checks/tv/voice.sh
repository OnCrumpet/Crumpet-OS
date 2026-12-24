# Who cannot see the screen has only this. Whether it is understood, nobody can check here.
says() { as_user --pipe --wait espeak-ng -v "$1" --stdout "$2" | wc -c | tee /dev/stderr | { read -r bytes; [ "$bytes" -gt 20000 ]; }; }
check "a voice can read the screen aloud" says fr "Choisissez votre langue"
