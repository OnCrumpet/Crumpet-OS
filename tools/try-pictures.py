import base64, glob, io
from PIL import Image
for name in sorted(glob.glob("shots/*.png")):
    small = io.BytesIO(); Image.open(name).convert("RGB").resize((960, 540)).save(small, "JPEG", quality=65)
    text = base64.b64encode(small.getvalue()).decode()
    print("PICTURE " + name, *(text[i:i + 1000] for i in range(0, len(text), 1000)), "PICTURE end", sep="\n", flush=True)
