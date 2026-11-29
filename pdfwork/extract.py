import json
import os
import sys
import urllib.request
import zipfile

ws = os.getcwd()
dl = os.path.join(ws, "pdfwork", "dl")
target = os.path.join(ws, "pdfwork", "py")
os.makedirs(dl, exist_ok=True)
os.makedirs(target, exist_ok=True)
print("dirs", os.path.isdir(dl), os.path.isdir(target))

j = json.load(urllib.request.urlopen("https://pypi.org/pypi/pymupdf/json", timeout=60))
cands = [
    u for u in j["urls"]
    if u["filename"].endswith("win_amd64.whl")
    and ("cp311-abi3" in u["filename"] or "cp313" in u["filename"] or "cp312" in u["filename"])
]
print("candidates:", [u["filename"] for u in cands][:5])
u = cands[0]
path = os.path.join(dl, u["filename"])
if not os.path.exists(path):
    urllib.request.urlretrieve(u["url"], path)
print("downloaded", path, os.path.getsize(path))

with zipfile.ZipFile(path) as z:
    z.extractall(target)

sys.path.insert(0, target)
import pymupdf

doc = pymupdf.open(os.path.join(ws, "Problem.pdf"))
print("pages", doc.page_count)
out = []
for i, p in enumerate(doc):
    out.append(f"===== PAGE {i + 1} =====")
    out.append(p.get_text())
text = "\n".join(out)
with open(os.path.join(ws, "pdfwork", "problem_text.txt"), "w", encoding="utf-8") as f:
    f.write(text)
print("TEXTLEN", len(text))
