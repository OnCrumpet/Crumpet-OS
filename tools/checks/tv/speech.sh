# "Find something" can only listen when what records and what understands are both here. No download is made here.
speech_options() {
  local help option; help=$(whisper-cli --help 2>&1) || return 1
  for option in --audio-ctx --suppress-nst --no-timestamps --no-prints --output-txt --prompt --no-fallback --beam-size --best-of; do
    grep -q -- "$option" <<<"$help" || { echo "$option is unknown"; return 1; }
  done
}
speech_records() { local help; help=$(pw-record --help 2>&1); grep -q -- --raw <<<"$help"; }
speech_list() { [ "$(grep -c '^ggml-.* https://' /usr/lib/crumpet-speech/models)" = 2 ] && [ -x /usr/lib/crumpet-speech/get ]; }
check "what understands speech takes our options" speech_options
check "what records can hand over the plain sound" speech_records
check "the list of speech downloads is whole" speech_list
