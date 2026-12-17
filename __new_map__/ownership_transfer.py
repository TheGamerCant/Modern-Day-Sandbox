from pathlib import Path
import re

OLD_STATE_FILES = list(Path("D:/GitHub/Modern-Day-Sandbox/__new_map__/states").glob("**/*.txt"))
NEW_STATE_FILES = list(Path("D:/GitHub/Modern-Day-Sandbox/history/states").glob("**/*.txt"))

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


    for file in NEW_STATE_FILES:
        state_id: int = int(file.name.split("-")[0].strip())

        with open(file) as f:
            txt = f.read()

        owner_and_cores: list[tuple[str, str]] = old_state_id_to_owner.get(state_id)

        new_txt = ""

        for arg, tag in owner_and_cores:
            new_txt += f"\n\t\t{arg} = {tag}"

        txt = txt.replace("history={", f"history={{{new_txt}")

        with open(file, "w") as f:
            f.write(txt)

if __name__ == "__main__":
    main()