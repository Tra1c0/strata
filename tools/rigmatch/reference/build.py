"""Bundle the reference preset builder without audio, models or dependencies."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent


def bundle():
    def read(name):
        return (HERE / name).read_text(encoding="utf-8")
    config = json.dumps(json.loads(read("bank.json")), ensure_ascii=False).replace("<", "\\u003c")
    return (read("index.in.html").replace("/*BANK_JS*/", read("bank.js"))
            .replace("/*PACK_JS*/", read("pack.js")).replace("/*MANIFEST*/", config))


if __name__ == "__main__":
    with Path("Strata-R1.1.html").open("x", encoding="utf-8") as f:
        f.write(bundle())
