from pathlib import Path
from bisect import bisect_right
import re

OLD_STATE_FILES = list(Path("D:/GitHub/Modern-Day-Sandbox/__new_map__/states").glob("**/*.txt"))
NEW_STATE_FILES = list(Path("D:/GitHub/Modern-Day-Sandbox/history/states").glob("**/*.txt"))

COUNTRIES_JSON = Path("D:/GitHub/Modern-Day-Sandbox/__code__/country_maker/countries.json")

#ADDED_STATES = sorted([285, 678, 925, 1133, 1136, 1151, 1159, 1183])
ADDED_STATES = []

def main():
    old_state_id_to_owner: dict[int, list[tuple[str, str]]] = {}
    for file in OLD_STATE_FILES:
        state_id: int = int(file.name.split("-")[0].strip())

        with open(file) as f:
            txt = f.read()
            owner: str = re.search(r"owner\s*=\s*(\w+)", txt)[1]
            cores: list[str] = re.findall(r"add_core_of\s*=\s*(\w+)", txt)
            claims: list[str] = re.findall(r"add_claim_by\s*=\s*(\w+)", txt)

            l = [("owner", owner)]
            l.extend([("add_core_of", c) for c in cores])
            l.extend([("add_claim_by", c) for c in claims])
            old_state_id_to_owner[state_id] = l


    total = len(OLD_STATE_FILES) + len(ADDED_STATES)

    old_to_new_state_ids = [0] + [
        new_id for new_id in range(1, total + 1)
        if new_id not in ADDED_STATES
    ]
    new_to_old_state_ids = {s: i for i, s in enumerate(old_to_new_state_ids)}

    for file in NEW_STATE_FILES:
        state_id: int = int(file.name.split("-")[0].strip())

        if state_id not in new_to_old_state_ids:
            continue

        with open(file) as f:
            txt = f.read()

        owner_and_cores = old_state_id_to_owner.get(new_to_old_state_ids.get(state_id))

        new_txt = ""

        for arg, tag in owner_and_cores:
            new_txt += f"\n\t\t{arg} = {tag}"

        txt = txt.replace("history={", f"history={{{new_txt}")

        with open(file, "w") as f:
            f.write(txt)

    if len(ADDED_STATES) > 0:
        with open(str(COUNTRIES_JSON), encoding="utf-8") as f:
            txt = f.read()

        CAPITAL_RE = re.compile(r'("capital": )(\d+)(?=,)')

        txt = CAPITAL_RE.sub(
            lambda m: f"{m[1]}{old_to_new_state_ids[int(m[2])]}",
            txt,
        )

        with open(str(COUNTRIES_JSON), "w", encoding="utf-8") as f:
            f.write(txt)

if __name__ == "__main__":
    main()