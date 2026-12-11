"""Extract UTF-16 snippets from legacy .doc for spec grep."""
import re
import sys
from pathlib import Path

def main():
    p = Path(sys.argv[1])
    data = p.read_bytes()
    print("magic", data[:8], "size", len(data))
    keywords = sys.argv[2:]
    if not keywords:
        keywords = [
            "Capability",
            "能力",
            "G7",
            "capability_service",
            "ListCapabilities",
            "GetCapability",
            "Invoke",
            "CancelInvocation",
            "六组",
            "契约",
        ]
    for kw in keywords:
        n = kw.encode("utf-16-le")
        i = data.find(n)
        if i < 0:
            print(f"\n=== {kw}: NOT FOUND ===")
            continue
        start = max(0, i - 800)
        end = min(len(data), i + 2500)
        t = data[start:end].decode("utf-16-le", errors="ignore")
        t = re.sub(r"[\x00-\x08\x0b\x0c\x0e-\x1f]", "", t)
        print(f"\n=== {kw} @ {i} ===")
        print(t[:3500])

if __name__ == "__main__":
    main()