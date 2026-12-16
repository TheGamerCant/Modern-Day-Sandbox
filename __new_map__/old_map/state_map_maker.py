"""Renders a labeled state map, similar to the mod's map/provinces.bmp, with
every state's territory stamped with its numeric state ID.

Reuses the same province -> state lookup approach as occupation_maker.py:
  1. Read history/states/*.txt to map each province id to the state id that
     owns it.
  2. Read map/definition.csv to map each province's RGB colour to its
     province id.
  3. Combine the two into a colour -> state id lookup table and apply it to
     map/provinces.bmp to get a per-pixel state id array.

Every province belonging to the same state is then rendered in one solid,
reproducible colour for that state (so state boundaries - not province
boundaries - are what's visible), and every disconnected blob of a state's
territory (a state can be split across multiple islands/exclaves) gets its
own centered, outlined state ID label.
"""

from pathlib import Path
from typing import Any
import re

import cv2
import numpy as np

MOD_DIRECTORY: Path = Path.cwd()
MOD_DIRECTORY = MOD_DIRECTORY.parents[1]

# Tunable label appearance.
MIN_BLOB_AREA_PX = 4
FONT = cv2.FONT_HERSHEY_SIMPLEX
FONT_SCALE = 0.35
TEXT_COLOR = (0, 0, 0)  # BGR - black text
OUTLINE_COLOR = (255, 255, 255)  # BGR - white outline, for legibility over any state colour
TEXT_THICKNESS = 1
OUTLINE_RADIUS_PX = 1  # how many pixels the outline halo extends around the text

# Tunable state colouring. State colours are randomised per state id but
# reproducible (same state always gets the same colour between runs).
BACKGROUND_COLOUR = (20, 20, 20)  # BGR - state id 0: sea, wasteland, or an unmapped province
STATE_COLOUR_MIN = 40
STATE_COLOUR_MAX = 230


# ---------------------------------------------------------------------------
# Clausewitz script parsing (same approach as occupation_maker.py, trimmed to
# just what's needed to read history/states/*.txt)
# ---------------------------------------------------------------------------

def load_file_to_string(filename: str) -> str:
    """Read a Clausewitz script file, stripping comments and resolving
    `@variable` definitions/references."""
    try:
        with open(filename, "r", encoding="utf-8") as file:
            variables: dict[str, str] = {}
            result: list[str] = []

            for line in file:
                line = line.rstrip("\n")

                in_single_quotes = False
                in_double_quotes = False

                processed_line = []

                i = 0
                while i < len(line):
                    c = line[i]

                    if (
                        c == "'"
                        and not in_double_quotes
                        and (i == 0 or line[i - 1] != "\\")
                    ):
                        in_single_quotes = not in_single_quotes

                    elif (
                        c == '"'
                        and not in_single_quotes
                        and (i == 0 or line[i - 1] != "\\")
                    ):
                        in_double_quotes = not in_double_quotes

                    if c == "#" and not in_single_quotes and not in_double_quotes:
                        break

                    processed_line.append(c)
                    i += 1

                processed_line = "".join(processed_line).strip()

                if processed_line.startswith("@"):
                    eq = processed_line.find("=")

                    if eq != -1:
                        var_name = processed_line[1:eq].strip()
                        var_value = processed_line[eq + 1:].strip()

                        variables[var_name] = var_value

                    continue

                for name, value in variables.items():
                    token = "@" + name
                    processed_line = processed_line.replace(token, value)

                result.append(processed_line)

            return "\n".join(result)

    except OSError:
        raise RuntimeError(f"Failed to open file: {filename}")


def parse_clausewitz(text: str) -> dict[Any, Any]:
    """Parse Clausewitz script text into nested dicts/lists. Duplicate keys
    within a block are collapsed into a list of values."""
    tokens = re.findall(r'"[^"]*"|[{}=]|[^\s{}=]+', text)

    def add_value(obj, key, value):
        if key in obj:
            if not isinstance(obj[key], list):
                obj[key] = [obj[key]]
            obj[key].append(value)
        else:
            obj[key] = value

    def parse_value(i):
        token = tokens[i]

        if token == "{":
            i += 1
            obj = {}
            arr = []

            has_keys = False

            while tokens[i] != "}":
                if i + 1 < len(tokens) and tokens[i + 1] == "=":
                    has_keys = True

                    key = tokens[i]
                    i += 2

                    value, i = parse_value(i)
                    add_value(obj, key, value)

                else:
                    value, i = parse_value(i)
                    arr.append(value)

            i += 1  # skip }

            return (obj if has_keys else arr), i

        elif token.startswith('"') and token.endswith('"'):
            return token[1:-1], i + 1

        elif re.fullmatch(r"-?\d+", token):
            return int(token), i + 1

        elif re.fullmatch(r"-?\d+\.\d+", token):
            return float(token), i + 1

        else:
            return token, i + 1

    result = {}
    i = 0

    if len(tokens) > 1 and tokens.count("{") - tokens.count("}") == 1:
        tokens.append("}")

    while i < len(tokens):
        if i + 1 < len(tokens) and tokens[i + 1] == "=":
            key = tokens[i]
            i += 2

            value, i = parse_value(i)
            add_value(result, key, value)
        else:
            i += 1

    return result


# ---------------------------------------------------------------------------
# Province / state lookup tables (same as occupation_maker.py)
# ---------------------------------------------------------------------------

def load_province_to_state_map(history_files_directory: Path) -> dict[int, int]:
    """Map each province id to the state id it belongs to, based on the mod's
    history/states files."""
    province_to_state_dict: dict[int, int] = {}

    for file in history_files_directory.iterdir():
        if file.suffix != ".txt":
            continue

        history_data = parse_clausewitz(load_file_to_string(file)).get("state")

        if not isinstance(history_data, dict):
            continue

        state_id: int = history_data.get("id")
        provs = history_data.get("provinces", [])
        state_provinces: list[int] = provs if provs and isinstance(provs, list) else [provs]

        for province in state_provinces:
            province_to_state_dict[province] = state_id

    return province_to_state_dict


def load_province_colour_to_id_map(definition_file_path: Path) -> dict[int, int]:
    """Map each province's RGB colour (packed as a single int) to its
    province id, based on the mod's map/definition.csv."""
    province_colour_to_id_dict: dict[int, int] = {}

    with open(definition_file_path, "r", encoding="utf-8") as f:
        for line in f:
            segments = line.split(";")[:4]

            if any(not str.isnumeric(entry) for entry in segments):
                continue

            colour = int(segments[1]) * 65536 + int(segments[2]) * 256 + int(segments[3])
            province_colour_to_id_dict[colour] = int(segments[0])

    return province_colour_to_id_dict


def build_state_id_image(provinces_bgr: np.ndarray, colour_to_state_dict: dict[int, int]) -> np.ndarray:
    """Build a per-pixel state-id array from a loaded provinces.bmp image."""
    encoded = (
        provinces_bgr[..., 2].astype(np.int32) * 65536
        + provinces_bgr[..., 1].astype(np.int32) * 256
        + provinces_bgr[..., 0].astype(np.int32)
    )

    look_up_table = np.zeros(256 * 256 * 256, dtype=np.int32)
    for key, value in colour_to_state_dict.items():
        look_up_table[key] = value

    return look_up_table[encoded]


def build_state_colour_image(state_ids_img: np.ndarray) -> np.ndarray:
    """Render every province belonging to the same state in one solid,
    reproducible colour for that state, so provinces stop being visually
    distinguishable and only state boundaries remain."""
    max_state_id = int(state_ids_img.max())

    colour_lookup = np.zeros((max_state_id + 1, 3), dtype=np.uint8)
    colour_lookup[0] = BACKGROUND_COLOUR

    for state_id in np.unique(state_ids_img):
        if state_id == 0:
            continue

        rng = np.random.default_rng(seed=int(state_id))
        colour_lookup[state_id] = rng.integers(STATE_COLOUR_MIN, STATE_COLOUR_MAX, size=3, dtype=np.uint8)

    return colour_lookup[state_ids_img]


# ---------------------------------------------------------------------------
# Labeling
# ---------------------------------------------------------------------------

def draw_outlined_text(image: np.ndarray, text: str, origin: tuple[int, int]) -> None:
    """Draw text with a thin outline behind it so it stays legible over any
    state colour underneath. Drawing the outline colour offset by a pixel in
    every direction (rather than just drawing the same text twice at two
    thicknesses) keeps the outline and fill perfectly registered as one solid
    glyph instead of visibly separate white/black strokes."""
    x, y = origin

    for dx in range(-OUTLINE_RADIUS_PX, OUTLINE_RADIUS_PX + 1):
        for dy in range(-OUTLINE_RADIUS_PX, OUTLINE_RADIUS_PX + 1):
            if dx == 0 and dy == 0:
                continue
            cv2.putText(image, text, (x + dx, y + dy), FONT, FONT_SCALE, OUTLINE_COLOR, TEXT_THICKNESS, cv2.LINE_AA)

    cv2.putText(image, text, (x, y), FONT, FONT_SCALE, TEXT_COLOR, TEXT_THICKNESS, cv2.LINE_AA)


def label_states(base_image: np.ndarray, state_ids_img: np.ndarray) -> np.ndarray:
    """Stamp each state's territory with its numeric state ID exactly once,
    centered on that state's largest connected blob (so a state split across
    multiple islands/exclaves is labeled on its biggest piece rather than
    getting a separate label on every piece)."""
    labeled_image = base_image.copy()

    state_ids = np.unique(state_ids_img)

    for state_id in state_ids:
        if state_id == 0:
            # 0 = no state assigned (sea, wasteland, or an unmapped province).
            continue

        mask = (state_ids_img == state_id).astype(np.uint8) * 255

        num_blobs, _labels, stats, centroids = cv2.connectedComponentsWithStats(mask, connectivity=8)

        if num_blobs <= 1:
            continue  # no foreground pixels found for this state id

        areas = stats[1:, cv2.CC_STAT_AREA]
        largest_blob_id = 1 + int(np.argmax(areas))

        if stats[largest_blob_id, cv2.CC_STAT_AREA] < MIN_BLOB_AREA_PX:
            continue

        cx, cy = centroids[largest_blob_id]
        label = str(int(state_id))

        (text_w, text_h), _baseline = cv2.getTextSize(label, FONT, FONT_SCALE, TEXT_THICKNESS)
        origin = (int(cx - text_w / 2), int(cy + text_h / 2))

        draw_outlined_text(labeled_image, label, origin)

    return labeled_image


# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------

def main() -> None:
    provinces_to_state_dict = load_province_to_state_map(MOD_DIRECTORY / "history/states")
    colours_to_province_dict = load_province_colour_to_id_map(MOD_DIRECTORY / "map/definition.csv")
    colour_to_state_dict: dict[int, int] = {
        colour: provinces_to_state_dict.get(province, 0) for colour, province in colours_to_province_dict.items()
    }

    provinces_file_path = MOD_DIRECTORY / "map/provinces.bmp"
    provinces_bgr = cv2.imread(str(provinces_file_path))

    if provinces_bgr is None:
        raise FileNotFoundError(f"Could not open {provinces_file_path}")

    state_ids_img = build_state_id_image(provinces_bgr, colour_to_state_dict)
    state_colour_image = build_state_colour_image(state_ids_img)

    labeled_image = label_states(state_colour_image, state_ids_img)

    out_path = Path.cwd() / "statemap-new.png"
    cv2.imwrite(str(out_path), labeled_image)

    print(f"Wrote labeled state map to {out_path}")


if __name__ == "__main__":
    main()
