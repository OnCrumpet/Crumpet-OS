# The voices are downloads, which a check should not make. The program and what gets them are here.
check "the natural voice's program starts" /usr/lib/crumpet-voice/piper --version
check "it has a voice to offer in German" grep -q '^de voice.onnx ' /usr/lib/crumpet-voice/voices
check "a language without one is refused" bash -c 'HOME=$(mktemp -d) /usr/lib/crumpet-voice/get ko; [ $? = 2 ]'
check "it was built with the compiler's protections" grep -q __stack_chk_fail /usr/lib/crumpet-voice/piper
