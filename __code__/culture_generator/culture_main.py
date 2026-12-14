import json
import math
from pathlib import Path
from typing import Any
import re
from time import perf_counter

class Culture:
    def __init__(
            self,
            token: str,
            colour: str = "",
            name: str = "",
            desc: str = "",
            red: int = 0,
            green: int = 0,
            blue: int = 0,
            super_culture: str | None = None
        ):
        self.token: str = token
        self.colour: str = colour
        self.name: str = name
        self.desc: str = desc
        self.red: int = red
        self.green: int = green
        self.blue: int = blue
        self.super_culture: str | None = super_culture
        self.index : int | None = None

    def __str__(self):
        return (
            f"Token: {self.token}\nName: {self.name}\nRed: {self.red}\n"
            f"Green: {self.green}\nBlue: {self.blue}\nSuper Culture: {self.super_culture}\n"
            f"Index: {self.index}\n"
        )

class SuperCulture:
    def __init__(
            self,
            token: str,
            colour: str = "",
            name: str = "",
            desc: str = "",
            red: int = 0,
            green: int = 0,
            blue: int = 0,
            subcultures: list[str] | None = None
        ):
        self.token: str = token
        self.colour: str = colour
        self.name: str = name
        self.desc: str = desc
        self.red: int = red
        self.green: int = green
        self.blue: int = blue
        self.subcultures: list[str] | None = subcultures
        self.subcultures_count: int = len(subcultures) if subcultures else 0
        self.index : int | None = None

def srgb_to_lab(red: float, green: float, blue: float) -> tuple[float, float, float]:
    # 1. sRGB (0–255) -> linear RGB
    def lin(c: float) -> float:
        c /= 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

    r = lin(red)
    g = lin(green)
    b = lin(blue)

    # 2. linear RGB -> XYZ, normalised to D65 white
    x = (0.4124*r + 0.3576*g + 0.1805*b) / 0.95047
    y = (0.2126*r + 0.7152*g + 0.0722*b) / 1.00000
    z = (0.0193*r + 0.1192*g + 0.9505*b) / 1.08883

    # 3. XYZ -> Lab
    def f(t: float) -> float:
        return t ** (1/3) if t > 0.008856 else 7.787*t + 16/116
    fx, fy, fz = f(x), f(y), f(z)

    return 116*fy - 16, 500*(fx - fy), 200*(fy - fz)

class TextColour:
    def __init__(self, indicator: str, red: int | float, green: int | float, blue: int | float):
        self.indicator = indicator
        self.red = float(red)
        self.green = float(green)
        self.blue = float(blue)

        self.l, self.a, self.b = srgb_to_lab(self.red, self.green, self.blue)

    def distance_to_colour(self, target_l: float, target_a: float, target_b: float) -> float:
        return (self.l - target_l) ** 2 + (self.a - target_a) ** 2 + (self.b - target_b) ** 2

    def __str__(self):
        return f"{self.indicator}: ({self.red}, {self.green}, {self.blue})"


def RgbToSingleNum(red: int, green: int, blue: int) -> str:
    r_out: int = round((float(red) / 255.0) * 10000)
    if r_out > 9999:
        r_out = 9999

    g_out: int = round((float(green) / 255.0) * 10000)
    if g_out > 9999:
        g_out = 9999

    b_out: int = round((float(blue) / 255.0) * 10000)
    if b_out > 9999:
        b_out = 9999

    return f"{r_out}{g_out:04d}.{b_out:04d}"

def LoadTextColours(text_colours_file: Path) -> list[TextColour]:
    with open(str(text_colours_file), "r") as f:
        text_colours = [TextColour(c[0], c[1], c[2], c[3]) for c in re.findall(r"(\S)\s*=\s*{\s*(\d+)\s+(\d+)\s+(\d+)\s*}", f.read())]

    return text_colours

def GetClosestTextColour(red: int | float, green: int | float, blue: int | float, text_colours: list[TextColour]) -> str:
    target_l, target_a, target_b = srgb_to_lab(float(red), float(green), float(blue))
    distances: list[tuple[float, str]] = [(t.distance_to_colour(target_l, target_a, target_b), t.indicator) for t in text_colours]
    distances = sorted(distances, key=lambda x: x[0])

    return distances[0][1]

def WriteOnActionsFile(
        cultures_list: list[Culture],
        super_cultures_list: list[SuperCulture], 
        on_actions_file: Path, 
        bucket_size: int, 
        largest_bucket: int, 
        max_culture_index: int, 
        max_super_culture_index: int
    ) -> None:
    with open(str(on_actions_file), "w", encoding="utf-8") as f:
        f.write(
            "on_actions = {\n\ton_startup = {\n\t\teffect = {\n\t\t\t"
            f"set_variable = {{ global.culture_bucket_size = {bucket_size} }}\n\t\t\t"
            f"set_variable = {{ global.culture_bucket_width = {largest_bucket} }}\n\n\t\t\t"
            "set_global_flag = FFTF_using_super_cultures_flag\n\n\t\t\t"
            f"resize_array = {{ array = global.culture_colour_array size = {max_culture_index + 1} value = 0 }}\n\t\t\t"
			f"resize_array = {{ array = global.culture_names_array  size = {max_culture_index + 1} value = 0 }}\n\n\t\t\t"
        )

        for culture in cultures_list:
            f.write(
                f"#{culture.red}, {culture.green}, {culture.blue}\n\t\t\t"
                f"set_variable = {{  global.culture_names_array^{culture.index} = token:FFTF_culture_{culture.token}_token }}\n\t\t\t"
                f"set_variable = {{ global.culture_colour_array^{culture.index} = {RgbToSingleNum(culture.red, culture.green, culture.blue)} }}\n\n\t\t\t"
            )

        f.write(
            f"resize_array = {{ array = global.super_culture_colour_array size = {max_super_culture_index + 1} value = 0 }}\n\t\t\t"
			f"resize_array = {{ array = global.super_culture_names_array  size = {max_super_culture_index + 1} value = 0 }}\n\n\t\t\t"
        )

        for super_culture in super_cultures_list:
            f.write(
                f"#{super_culture.red}, {super_culture.green}, {super_culture.blue}\n\t\t\t"
                f"set_variable = {{  global.super_culture_names_array^{super_culture.index} = token:FFTF_super_culture_{super_culture.token}_token }}\n\t\t\t"
                f"set_variable = {{ global.super_culture_colour_array^{super_culture.index} = {RgbToSingleNum(super_culture.red, super_culture.green, super_culture.blue)} }}\n\n\t\t\t"
            )

        r, g, b = GetPieColourComponents(RgbToSingleNum(cultures_list[0].red, cultures_list[0].green, cultures_list[0].blue))
        pie_value = (((b * 40 + g) * 40 + r) * 73 + 72)

        f.write(
            "# Initialise any state without a culture to 100% other\n\t\t\t"
            "every_state = {\n\t\t\t\t"
            "if = {\n\t\t\t\t\t"
            "limit = { NOT = { has_variable = culture_index_array^num } }\n\t\t\t\t\t"
            "add_to_array = { culture_index_array = 0 }\n\t\t\t\t\t"
            "add_to_array = { culture_value_array = 100.000 }\n\t\t\t\t\t"
            "add_to_array = { state_pie_frames = 73 }\n\t\t\t\t\t"
            f"add_to_array = {{ state_pie_values = {pie_value} }}\n\t\t\t\t\t"
            "set_variable = { culture_colour = global.culture_colour_array^0 }\n\t\t\t\t"
            "}\n\t\t\t}\n\t\t}\n\t}\n}"
        )

def WriteScriptedEffectsFile(cultures_list: list[Culture], super_cultures_list: list[SuperCulture], scripted_effects_file: Path):
    culture_token_to_index_dict: dict[str, int] = {culture.token : i for i, culture in enumerate(cultures_list)}
    super_culture_token_to_index_dict: dict[str, int] = {super_culture.token : i for i, super_culture in enumerate(super_cultures_list)}

    with open(str(scripted_effects_file), "w", encoding="utf-8") as f:
        f.write(
            "FFTF_toggle_super_cultures_view = {\n\tif = {\n\t\tlimit = { has_global_flag = FFTF_using_super_cultures_flag }\n\t\tclr_global_flag = "
		    "FFTF_using_super_cultures_flag\n\t\tFFTF_reset_culture_data = yes\n\t}\n\telse = {\n\t\tset_global_flag = FFTF_using_super_cultures_flag"
            "\n\t\tFFTF_culture_data_to_super = yes\n\t}\n\n\tevery_state = { STATE_get_culture_colours = yes }\n}\n\nFFTF_culture_data_to_super = {"
        )

        for culture in cultures_list:
            if culture.super_culture:
                super_culture_index: int = super_culture_token_to_index_dict.get(culture.super_culture)
                f.write(
                    f"\n\n\tset_variable = {{  global.culture_names_array^{culture.index} = token:FFTF_super_culture_{super_cultures_list[super_culture_index].token}_token }}"
                    f"\n\tset_variable = {{   global.culture_desc_array^{culture.index} = token:FFTF_super_culture_{super_cultures_list[super_culture_index].token}_desc_token }}"
                    f"\n\tset_variable = {{ global.culture_colour_array^{culture.index} = {RgbToSingleNum(super_cultures_list[super_culture_index].red, super_cultures_list[super_culture_index].green, super_cultures_list[super_culture_index].blue)} }}"
                )

def WriteTokensFile(cultures_list: list[Culture], super_cultures_list: list[SuperCulture], culture_tokens_file: Path):
    with open(str(culture_tokens_file), "w", encoding="utf-8") as f:

        for culture in cultures_list:
            f.write(
                f"FFTF_culture_{culture.token}_token\n"
            )
        for super_culture in super_cultures_list:
            f.write(
                f"FFTF_super_culture_{super_culture.token}_token\n"
            )

def WriteLocalisationFile(cultures_list: list[Culture], super_cultures_list: list[SuperCulture], localisation_file: Path) -> None:
    with open(str(localisation_file), "w", encoding="utf-8") as f:
        f.write('\ufeff')
        f.write(
"""l_english:
 MAPMODE_FFTF_CULTURE_MAP_MODE: "§YCulture§! map mode"
 MAPMODE_FFTF_CULTURE_MAP_MODE_NAME: "Culture"
 MAPMODE_FFTF_CULTURE_MAP_MODE_DESCRIPTION: ""

 FFTF_culture_map_mode_tooltip: "[GetCultureMapModeTT]"
 FFTF_culture_map_mode_tooltip_delayed: "[GetCulturesListNoRecursion]"

 get_culture_map_loc: "[GetCultureToAddIndexSub]"
 
 FFTF_culture_state_is_homogenous: "The culture of §Y[FROM.GetName]§! is [?dem1.GetTokenLocalizedKey]."
 FFTF_culture_state_is_nearly_homogenous: "The culture of §Y[FROM.GetName]§! is almost entirely [?dem1.GetTokenLocalizedKey]."
 FFTF_culture_state_has_large_majority_no_minority: "The culture of §Y[FROM.GetName]§! is overwhelmingly [?dem1.GetTokenLocalizedKey]."
 FFTF_culture_state_has_large_majority_one_minority: "The culture of §Y[FROM.GetName]§! is overwhelmingly [?dem1.GetTokenLocalizedKey], with a large [?dem2.GetTokenLocalizedKey] minority."
 FFTF_culture_state_has_large_majority_two_minorities: "The culture of §Y[FROM.GetName]§! is overwhelmingly [?dem1.GetTokenLocalizedKey], with large [?dem2.GetTokenLocalizedKey] and [?dem3.GetTokenLocalizedKey] minorities."
 FFTF_culture_state_has_simple_majority_no_minority: "The culture of §Y[FROM.GetName]§! is majority [?dem1.GetTokenLocalizedKey]."
 FFTF_culture_state_has_simple_majority_one_minority: "The culture of §Y[FROM.GetName]§! is majority [?dem1.GetTokenLocalizedKey], with a large [?dem2.GetTokenLocalizedKey] minority."
 FFTF_culture_state_has_simple_majority_two_minorities: "The culture of §Y[FROM.GetName]§! is majority [?dem1.GetTokenLocalizedKey], with large [?dem2.GetTokenLocalizedKey] and [?dem3.GetTokenLocalizedKey] minorities."
 FFTF_culture_state_has_simple_majority_three_minorities: "The culture of §Y[FROM.GetName]§! is majority [?dem1.GetTokenLocalizedKey], with large [?dem2.GetTokenLocalizedKey], [?dem3.GetTokenLocalizedKey] and [?dem4.GetTokenLocalizedKey] minorities."
 FFTF_culture_state_has_plurality_no_minority: "The culture of §Y[FROM.GetName]§! is plurality [?dem1.GetTokenLocalizedKey]."
 FFTF_culture_state_has_plurality_one_minority: "The culture of §Y[FROM.GetName]§! is plurality [?dem1.GetTokenLocalizedKey], with a large [?dem2.GetTokenLocalizedKey] minority."
 FFTF_culture_state_has_plurality_two_minorities: "The culture of §Y[FROM.GetName]§! is plurality [?dem1.GetTokenLocalizedKey], with large [?dem2.GetTokenLocalizedKey] and [?dem3.GetTokenLocalizedKey] minorities."
 FFTF_culture_state_has_plurality_three_minorities: "The culture of §Y[FROM.GetName]§! is plurality [?dem1.GetTokenLocalizedKey], with large [?dem2.GetTokenLocalizedKey], [?dem3.GetTokenLocalizedKey] and [?dem4.GetTokenLocalizedKey] minorities."
 FFTF_culture_state_mostly_other: "The culture of §Y[FROM.GetName]§! has no clear cultural majority or plurality."
 
 FFTF_cultures_list_row_std: "[?dem1_name.GetTokenLocalizedKey] - [?dem1_val|2%%]\\n[GetCulturesListStd]"
 FFTF_cultures_list_row_super: "[?dem1_name.GetTokenLocalizedKey] - [?dem1_val|2%%]\\n[GetCulturesListSuper]"

 FFTF_culture_map_mode_1_row: "[?loc_row_1.GetTokenLocalizedKey] - [?value_row_1|2%%]"
 FFTF_culture_map_mode_2_row: "[?loc_row_1.GetTokenLocalizedKey] - [?value_row_1|2%%]\\n[?loc_row_2.GetTokenLocalizedKey] - [?value_row_2|2%%]"
 FFTF_culture_map_mode_3_row: "[?loc_row_1.GetTokenLocalizedKey] - [?value_row_1|2%%]\\n[?loc_row_2.GetTokenLocalizedKey] - [?value_row_2|2%%]\\n[?loc_row_3.GetTokenLocalizedKey] - [?value_row_3|2%%]"
 FFTF_culture_map_mode_4_row: "[?loc_row_1.GetTokenLocalizedKey] - [?value_row_1|2%%]\\n[?loc_row_2.GetTokenLocalizedKey] - [?value_row_2|2%%]\\n[?loc_row_3.GetTokenLocalizedKey] - [?value_row_3|2%%]\\n[?loc_row_4.GetTokenLocalizedKey] - [?value_row_4|2%%]"
 FFTF_culture_map_mode_5_row: "[?loc_row_1.GetTokenLocalizedKey] - [?value_row_1|2%%]\\n[?loc_row_2.GetTokenLocalizedKey] - [?value_row_2|2%%]\\n[?loc_row_3.GetTokenLocalizedKey] - [?value_row_3|2%%]\\n[?loc_row_4.GetTokenLocalizedKey] - [?value_row_4|2%%]\\n[?loc_row_5.GetTokenLocalizedKey] - [?value_row_5|2%%]"
 FFTF_culture_map_mode_6_row: "[?loc_row_1.GetTokenLocalizedKey] - [?value_row_1|2%%]\\n[?loc_row_2.GetTokenLocalizedKey] - [?value_row_2|2%%]\\n[?loc_row_3.GetTokenLocalizedKey] - [?value_row_3|2%%]\\n[?loc_row_4.GetTokenLocalizedKey] - [?value_row_4|2%%]\\n[?loc_row_5.GetTokenLocalizedKey] - [?value_row_5|2%%]\\n[?loc_row_6.GetTokenLocalizedKey] - [?value_row_6|2%%]"
 FFTF_culture_map_mode_7_row: "[?loc_row_1.GetTokenLocalizedKey] - [?value_row_1|2%%]\\n[?loc_row_2.GetTokenLocalizedKey] - [?value_row_2|2%%]\\n[?loc_row_3.GetTokenLocalizedKey] - [?value_row_3|2%%]\\n[?loc_row_4.GetTokenLocalizedKey] - [?value_row_4|2%%]\\n[?loc_row_5.GetTokenLocalizedKey] - [?value_row_5|2%%]\\n[?loc_row_6.GetTokenLocalizedKey] - [?value_row_6|2%%]\\n[?loc_row_7.GetTokenLocalizedKey] - [?value_row_7|2%%]\"
 FFTF_culture_map_mode_8_row: "[?loc_row_1.GetTokenLocalizedKey] - [?value_row_1|2%%]\\n[?loc_row_2.GetTokenLocalizedKey] - [?value_row_2|2%%]\\n[?loc_row_3.GetTokenLocalizedKey] - [?value_row_3|2%%]\\n[?loc_row_4.GetTokenLocalizedKey] - [?value_row_4|2%%]\\n[?loc_row_5.GetTokenLocalizedKey] - [?value_row_5|2%%]\\n[?loc_row_6.GetTokenLocalizedKey] - [?value_row_6|2%%]\\n[?loc_row_7.GetTokenLocalizedKey] - [?value_row_7|2%%]\\n[?loc_row_8.GetTokenLocalizedKey] - [?value_row_8|2%%]\"
 
 FFTF_culture_pie_list: "[GetCulturesList]"
 FFTF_culture_pie_tt: "[GetCulturePieTT]"
 FFTF_culture_pie_formatted_tt: "[?local_culture_token.GetTokenLocalizedKey] - [?local_culture_value|2%%]"\n"""
)
        for culture in cultures_list:
            f.write(
                f"\n FFTF_culture_{culture.token}_token: \"§{culture.colour}{culture.name}§!\""
                f"\n FFTF_culture_{culture.token}_token_index: \"{culture.index}\""
            )

        f.write("\n")

        for super_culture in super_cultures_list:
            f.write(
                f"\n FFTF_super_culture_{super_culture.token}_token: \"§{super_culture.colour}{super_culture.name}§!\""
                f"\n FFTF_super_culture_{super_culture.token}_token_index: \"-{super_culture.index}\""
            )

def LoadCulturesFromJson(text_colours: list[TextColour]) -> list[Culture]:
    culture_list: list[Culture] = []

    with open("cultures.json", "r", encoding="utf-8") as json_file:
        json_data = json.load(json_file)

        for culture in json_data.get("cultures"):
            culture_class = Culture(
                token = culture.get("token"),
                red = culture.get("red", 0),
                green = culture.get("green", 0),
                blue = culture.get("blue", 0),
                colour = culture.get("colour", ""),
                name = culture.get("name", ""),
                desc = culture.get("desc", ""),
                super_culture = culture.get("super_culture", None)
            )

            if "colour" not in culture:
                culture_class.colour = GetClosestTextColour(
                    culture_class.red,
                    culture_class.green,
                    culture_class.blue,
                    text_colours
                )

            culture_list.append(culture_class)

    return culture_list

def LoadSuperCulturesFromJson(cultures_list: list[Culture], text_colours: list[TextColour]) -> list[SuperCulture]:
    super_culture_list: list[SuperCulture] = []

    super_to_sub_dict: dict[str, list[str]] = {}
    for culture in cultures_list:
        if culture.super_culture and culture.super_culture != "":
            if culture.super_culture in super_to_sub_dict:
                super_to_sub_dict[culture.super_culture].append(culture.token)
            else:
                super_to_sub_dict[culture.super_culture] = [culture.token]

    with open("cultures.json", "r", encoding="utf-8") as json_file:
        json_data = json.load(json_file)

        for super_culture in json_data.get("super_cultures"):
            super_culture_class = SuperCulture(
                token = super_culture.get("token"),
                red = super_culture.get("red", 0),
                green = super_culture.get("green", 0),
                blue = super_culture.get("blue", 0),
                colour = super_culture.get("colour", ""),
                name = super_culture.get("name", ""),
                desc = super_culture.get("desc", ""),
                subcultures=super_to_sub_dict.get(super_culture.get("token"), None)
            )

            if "colour" not in super_culture:
                super_culture_class.colour = GetClosestTextColour(
                    super_culture_class.red,
                    super_culture_class.green,
                    super_culture_class.blue,
                    text_colours
                )

            super_culture_list.append(super_culture_class)

    return super_culture_list

def GetBucketSize(super_cultures_list: list[SuperCulture], non_super_cultures_count: int) -> list[Any]:
    bucket_size: int = 2
    return_cultures_index: list[list[str]] = []
    total_size = math.inf
    return_largest_bucket: int = 0
    
    for i in range(2, super_cultures_list[-1].subcultures_count + 1):
        cultures_indexed: list[list[str]] = [
            [] for i in range(math.ceil(super_cultures_list[-1].subcultures_count / i))
        ]
        for super_culture in super_cultures_list:
            cultures_indexed[math.ceil(super_culture.subcultures_count / i) - 1].append(super_culture.token)

        largest_bucket: int = max((len(sublist) for sublist in cultures_indexed), default=0)
        culture_array_size: int = sum([i * j * largest_bucket for j in range(1, len(cultures_indexed))]) + (len(cultures_indexed[-1]) * i * len(cultures_indexed))
        super_culture_array_size: int = int(culture_array_size / i)

        empty_space: int = 0
        for j in range(len(cultures_indexed) - 1):
            empty_space += (largest_bucket - len(cultures_indexed[j])) * i * (j + 1)

        this_array_size: int = culture_array_size + super_culture_array_size

        if empty_space < non_super_cultures_count:
            this_array_size += non_super_cultures_count - empty_space

        if this_array_size <= total_size:
            total_size = this_array_size
            bucket_size = i
            return_cultures_index = cultures_indexed
            return_largest_bucket = largest_bucket
            
    
    return [bucket_size, return_cultures_index, return_largest_bucket]

def ComputeNewIndexes(
        cultures_list: list[Culture], 
        super_cultures_list: list[SuperCulture],
        bucket_size: int, 
        largest_bucket: int,
        cultures_indexed: list[list[str]]
    ) -> list[int]:
    culture_token_to_list_index_dict: dict[str, int] = {culture.token : i for i, culture in enumerate(cultures_list)}
    super_culture_token_to_list_index_dict: dict[str, int] = {super_culture.token : i for i, super_culture in enumerate(super_cultures_list)}
    non_super_cultures_list: list[Culture] = [culture for culture in cultures_list if not culture.super_culture and culture.token != "other"]

    cultures_list[culture_token_to_list_index_dict.get("other")].index = 0
    culture_token_to_list_index_dict.pop("other")

    current_culture_index: int = 1
    current_super_culture_index: int = 1
    max_culture_index: int = 1
    max_super_culture_index: int = 0

    cultures_indexed.append([])
    for i in range(len(cultures_indexed)):
        for j in range(largest_bucket):
            if j < len(cultures_indexed[i]):
                super_culture_index: int = super_culture_token_to_list_index_dict.get(cultures_indexed[i][j])

                super_cultures_list[super_culture_index].index = current_super_culture_index
                max_super_culture_index = current_super_culture_index

                subculture_tokens: list[str] = super_cultures_list[super_culture_index].subcultures 
                for k, subculture in enumerate(subculture_tokens):
                    culture_index: int = culture_token_to_list_index_dict.get(subculture)
                    cultures_list[culture_index].index = current_culture_index + k
                    max_culture_index = current_culture_index + k

            elif len(non_super_cultures_list) > 0:
                for k in range(bucket_size * (i + 1)):
                    if len(non_super_cultures_list) <= 0:
                        break

                    culture_index: int = culture_token_to_list_index_dict.get(non_super_cultures_list[0].token)
                    cultures_list[culture_index].index = current_culture_index + k
                    max_culture_index = current_culture_index + k
                    non_super_cultures_list.pop(0)

            current_culture_index += bucket_size * (i + 1)
            current_super_culture_index += 1

    return [max_culture_index, max_super_culture_index]

def FindHistoryBlock(text: str) -> tuple[int, int]:
    if "history" not in text:
        raise ValueError("Could not find a history = { ... } block in file.")

    open_brace_pos: int = text.find("{", text.find("history"))
    close_brace_pos: int = open_brace_pos + 1

    brace_count: int = 1
    while brace_count != 0:
        if (text[close_brace_pos] == '}'):
            brace_count -= 1
        elif (text[close_brace_pos] == '{'):
            brace_count += 1

        close_brace_pos += 1


    return open_brace_pos + 1, close_brace_pos - 1

# Must match @culture_onmap_theshold in FFTF_culture_scripted_effects.txt
CULTURE_ONMAP_THRESHOLD: float = 15.0
# 72 pie frames exist (idx 0..71)
PIE_MAX_ROTATION: int = 71

def TrueRound(value: float) -> int:
    # 0.5 rounds up (Python's round() would round to even). The inner round() strips float noise
    # such as 8.999999999 so it doesn't land on the wrong side of a .5 boundary
    return math.floor(round(value, 6) + 0.5)

def GetPieRotation(pcntge_to_fill: float) -> int:
    # Mirrors the local_rot calculation in STATE_get_culture_colours_and_pie
    if pcntge_to_fill < 45:
        rot: int = TrueRound(pcntge_to_fill / 2.5)
    elif pcntge_to_fill < 61:
        rot = TrueRound((pcntge_to_fill - 45) / 2 + 18)
    elif pcntge_to_fill < 73:
        rot = TrueRound((pcntge_to_fill - 61) / 1.5 + 26)
    elif pcntge_to_fill < 83:
        rot = TrueRound((pcntge_to_fill - 73) + 34)
    elif pcntge_to_fill < 92:
        rot = TrueRound((pcntge_to_fill - 83) / 0.75 + 44)
    else:
        rot = TrueRound((pcntge_to_fill - 93) / 0.5 + 56)

    return max(0, min(PIE_MAX_ROTATION, rot))

def GetPieColourComponents(colour_num: str) -> tuple[int, int, int]:
    # Mirrors the culture_r / culture_g / culture_b calculation in STATE_get_culture_colours_and_pie
    c: float = float(colour_num)
    r: int = TrueRound(c * 0.0001 * 0.0039)
    g: int = TrueRound((c * 0.0001) % 1 * 39)
    b: int = TrueRound((c % 1) * 39)

    return r, g, b

def GenerateOutStringForStateFile(
        state_pie_list: list[tuple[str, float]],
        culture_to_index: dict[str, int], 
        culture_dict: dict[str, int], 
        super_culture_to_index: dict[str, int], 
        super_culture_dict: dict[str, int], 
        cultures_list: list[Culture], 
        super_cultures_list: list[SuperCulture]
    ) -> str:
    # Main array
    out_string = "\n\n".join([f"\t\tadd_to_array = {{ culture_index_array = {culture_to_index[k]} }}\n\t\tadd_to_array = {{ culture_value_array = {v:.3f} }}" for k, v in state_pie_list])

    culture_entries: list[list[Any]] = [
        [culture_to_index[k], round(v, 3), cultures_list[culture_dict[k]]] for k, v in state_pie_list
    ]

    # Super culture array - merge subcultures into their super culture
    super_entries_dict: dict[str, list[Any]] = {}
    has_super_cultures: bool = False

    for culture_token, value in state_pie_list:
        culture: Culture = cultures_list[culture_dict[culture_token]]
        value_3dp: float = round(value, 3)

        # Regular culture
        if not culture.super_culture:
            super_entries_dict[culture_token] = [culture_to_index[culture_token], value_3dp, culture]

        # Super culture not yet added
        elif culture.super_culture not in super_entries_dict:
            super_culture: SuperCulture = super_cultures_list[super_culture_dict[culture.super_culture]]
            super_entries_dict[culture.super_culture] = [super_culture_to_index[culture.super_culture], value_3dp, super_culture]
            has_super_cultures = True

        # Super culture present already in state
        else:
            super_entries_dict[culture.super_culture][1] = round(super_entries_dict[culture.super_culture][1] + value_3dp, 3)

    # Merging can push a super culture above entries that preceded it, so re-sort like STATE_get_super_culture_array
    # (value descending, ties broken by higher index first)
    super_entries: list[list[Any]] = sorted(super_entries_dict.values(), key=lambda e: (e[1], e[0]), reverse=True)

    if has_super_cultures:
        out_string += "\n\n"
        out_string += "\n\n".join([f"\t\tadd_to_array = {{ super_culture_index_array = {e[0]} }}\n\t\tadd_to_array = {{ super_culture_value_array = {e[1]:.3f} }}" for e in super_entries])

    # Pie, colours - STATE_get_culture_colours_and_pie uses the super culture array if the state has one
    pie_entries: list[list[Any]] = super_entries if has_super_cultures else culture_entries

    # Pie segments are built smallest -> largest
    pie_values: list[int] = []
    pie_frames: list[int] = []
    total_covered: float = 0.0

    for index, value, culture_obj in reversed(pie_entries):
        local_rot: int = GetPieRotation(100 - total_covered)
        r, g, b = GetPieColourComponents(RgbToSingleNum(culture_obj.red, culture_obj.green, culture_obj.blue))

        pie_values.append(((b * 40 + g) * 40 + r) * 73 + local_rot)
        pie_frames.append(local_rot + 1)

        total_covered = round(total_covered + value, 3)

    out_string += "\n\n"
    out_string += "\n\n".join([f"\t\tadd_to_array = {{ state_pie_values = {pv} }}\n\t\tadd_to_array = {{ state_pie_frames = {pf} }}" for pv, pf in zip(pie_values, pie_frames)])

    # Map colours - largest culture, then the next largest non-"other" culture above the on-map threshold
    largest: Culture | SuperCulture = pie_entries[0][2]
    out_string += f"\n\n\t\tset_variable = {{ culture_colour = {RgbToSingleNum(largest.red, largest.green, largest.blue)} }}"

    for index, value, culture_obj in pie_entries[1:]:
        if index != 0 and value >= CULTURE_ONMAP_THRESHOLD:
            out_string += f"\n\t\tset_variable = {{ culture_colour_2 = {RgbToSingleNum(culture_obj.red, culture_obj.green, culture_obj.blue)} }}"
            break

    return out_string

def WriteHistoryStateFiles(
        history_states_folder: Path, 
        cultures_list: list[Culture],
        super_cultures_list: list[SuperCulture]
    ):
    with open("state_cultures.json", "r", encoding="utf-8") as json_file:
        json_data = json.load(json_file)

    state_to_culture_pies: dict[int, dict[str, float]] = {int(k): v for k, v in json_data.items()}   

    state_files: list[Path] = list(history_states_folder.glob("**/*.txt"))

    culture_to_index: dict[str, int] = {c.token: c.index for c in cultures_list}
    culture_dict: dict[str, int] = {c.token: i for i, c in enumerate(cultures_list)}

    super_culture_to_index: dict[str, int] = {sc.token: -sc.index for sc in super_cultures_list}
    super_culture_dict: dict[str, int] = {sc.token: i for i, sc in enumerate(super_cultures_list)}

    for file in state_files:
        state_no: int = int(file.name.split("-", 1)[0])
        if state_no not in state_to_culture_pies:
            continue

        state_pie_list: list[tuple[str, float]] = [(k, v) for k, v in state_to_culture_pies.get(state_no).items()]
        state_pie_sum: float = sum([pcnt for culture, pcnt in state_pie_list])
        if state_pie_sum != 100.0:
            print(f"WARNING: State {state_no}'s culture values do not add up to 100.0 ({state_pie_sum})")

            mult: float = 100.0 / state_pie_sum
            state_pie_list = [(k, v * mult) for k, v in state_pie_list]
    
        state_pie_list = sorted(state_pie_list, key=lambda x: x[1], reverse=True)

        out_string = GenerateOutStringForStateFile(state_pie_list, culture_to_index, culture_dict, super_culture_to_index, super_culture_dict, cultures_list, super_cultures_list)

        with open(str(file), "r", encoding="utf-8") as f:
            state_content: str = f.read()

        culture_delineators = re.compile(
            r'(###Culture Start###)(.*?)(###Culture End###)',
            re.DOTALL
        )

        if culture_delineators.search(state_content):
            replacement = f'\\1\n{out_string}\n\t\t\\3'
            new_content = culture_delineators.sub(replacement, state_content, count=1)
        else:
            content_start, content_end = FindHistoryBlock(state_content)

            insertion = (
                f'\n\t\t###Culture Start###\n'
                f'{out_string}\n'
                f'\t\t###Culture End###\n\t'
            )
            new_content = (
                state_content[:content_end] +
                insertion +
                state_content[content_end:]
            )

        with open(str(file), 'w', encoding='utf-8') as f:
            f.write(new_content)

def main():
    time_start: float = perf_counter()

    mod_directory: Path = Path.cwd()
    mod_directory = mod_directory.parents[1]

    on_actions_file: Path = mod_directory / "common/on_actions/FFTF_culture_on_actions.txt"
    text_colours_file: Path = mod_directory / "interface/FFTF_localisation_colouring.gfx"
    scripted_effects_file: Path = mod_directory / "common/scripted_effects/FFTF_culture_toggle_scripted_effects.txt"
    culture_tokens_file: Path = mod_directory / "common/synchronized_dynamic_tokens/FFTF_culture_tokens.txt"
    localisation_file: Path = mod_directory / "localisation/english/FFTF_culture_l_english.yml"
    history_states_folder: Path = mod_directory / "history/states"
    history_countries_folder: Path = mod_directory / "history/countries"

    text_colours: list[TextColour] = LoadTextColours(text_colours_file)

    cultures_list: list[Culture] = LoadCulturesFromJson(text_colours)
    super_cultures_list: list[SuperCulture] = LoadSuperCulturesFromJson(cultures_list, text_colours)

    super_cultures_list.sort(key=lambda x : x.subcultures_count)
    non_super_cultures_count: int = len(cultures_list) - sum([culture.subcultures_count for culture in super_cultures_list])
    bucket_size, cultures_indexed, largest_bucket = GetBucketSize(super_cultures_list, non_super_cultures_count)

    max_culture_index, max_super_culture_index = ComputeNewIndexes(cultures_list, super_cultures_list, bucket_size, largest_bucket, cultures_indexed)

    cultures_list.sort(key=lambda x : x.index)

    WriteOnActionsFile(cultures_list, super_cultures_list, on_actions_file, bucket_size, largest_bucket, max_culture_index, max_super_culture_index)
    WriteTokensFile(cultures_list, super_cultures_list, culture_tokens_file)
    #WriteScriptedEffectsFile(cultures_list, super_cultures_list, scripted_effects_file)
    WriteLocalisationFile(cultures_list, super_cultures_list, localisation_file)

    WriteHistoryStateFiles(history_states_folder, cultures_list, super_cultures_list)

    time_taken: float = perf_counter()- time_start
    print(f"Time taken: {time_taken:.3}s")


if __name__ == "__main__":
    main()