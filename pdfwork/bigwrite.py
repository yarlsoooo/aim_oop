import os
os.makedirs("pdfwork", exist_ok=True)
data = b"x" * 5000000
with open("pdfwork/tmpbig.bin", "wb") as f:
    f.write(data)
print("wrote", os.path.getsize("pdfwork/tmpbig.bin"))
os.remove("pdfwork/tmpbig.bin")
