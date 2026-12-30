"""Check the release without loading programs, models or external packages."""
import hashlib
from pathlib import Path

def main():
    root = Path(__file__).resolve().parent
    seen = set()
    failures = []
    for line in (root / "SHA256SUMS.txt").read_text(encoding="utf-8").splitlines():
        digest, name = line.split("  ", 1)
        path = (root / name).resolve()
        if root not in path.parents or path in seen:
            raise ValueError(f"Invalid path: {name}")
        seen.add(path)
        h = hashlib.sha256()
        try:
            with path.open("rb") as f:
                for block in iter(lambda:f.read(1024*1024), b""):
                    h.update(block)
        except OSError:
            failures.append(name)
            continue
        if h.hexdigest() != digest:
            failures.append(name)
    if not seen or failures:
        raise SystemExit("Failed: " + ", ".join(failures))
    print(f"OK: {len(seen)} files verified")

if __name__ == "__main__":
    main()
