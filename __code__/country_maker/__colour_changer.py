from typing import Any
import json
from colorsys import rgb_to_hsv, hsv_to_rgb

def clamp(n: float | int, min_val: float | int, max_val: float | int) -> float | int:
    if n < min_val:
        return min_val
    elif n > max_val:
        return max_val
    else:
        return n
    
def modifiy_uint8_rgb_colour(red: int, green: int, blue: int, saturation: float = 1.0, brightness: float = 1.0) -> tuple[int, int, int]:
    h, s, v = rgb_to_hsv(float(red) / 255.0, float(green) / 255.0, float(blue) / 255.0)

    s *= saturation
    v *= brightness

    r, g, b = hsv_to_rgb(h, s, v)
    return clamp(round(r * 255), 0, 255), clamp(round(g * 255), 0, 255), clamp(round(b * 255), 0, 255)

def country_modify_colour(country_json: Any, saturation: float = 1.0, brightness: float = 1.0):
    r: float = float(country_json["red"]) / 255.0
    g: float = float(country_json["green"]) / 255.0
    b: float = float(country_json["blue"]) / 255.0

    h, s, v = rgb_to_hsv(r, g, b)

    s *= saturation
    v *= brightness

    r, g, b = hsv_to_rgb(h, s, v)
    country_json["red"] = clamp(round(r * 255), 0, 255)
    country_json["green"] = clamp(round(g * 255), 0, 255)
    country_json["blue"] = clamp(round(b * 255), 0, 255)

def modify_countries(countries_to_modifiy: list[str], saturation: float = 1.0, brightness: float = 1.0):
    countries_json: Any = None
    with open("countries.json", "r", encoding="utf-8") as json_file:
        countries_json = json.load(json_file)

    if len(countries_to_modifiy) == 0:
        for country in countries_json.get("countries"):
            country_modify_colour(country, saturation=saturation, brightness=brightness)
        for country in countries_json.get("dynamic_countries"):
            country_modify_colour(country, saturation=saturation, brightness=brightness)
        for country in countries_json.get("cosmetic_countries"):
            country_modify_colour(country, saturation=saturation, brightness=brightness)
    
    else:
        countries_set: set[str] = set(countries_to_modifiy)

        for country in [country for country in countries_json.get("countries") if country.get("tag") in countries_set]:
            country_modify_colour(country, saturation=saturation, brightness=brightness)
        for country in [country for country in countries_json.get("dynamic_countries") if country.get("tag") in countries_set]:
            country_modify_colour(country, saturation=saturation, brightness=brightness)
        for country in [country for country in countries_json.get("cosmetic_countries") if country.get("tag") in countries_set]:
            country_modify_colour(country, saturation=saturation, brightness=brightness)

    with open("countries.json", "w", encoding="utf-8") as json_file:
        json_file.write(json.dumps(countries_json, indent="\t", ensure_ascii=False))

def main():
    modify_countries(
        countries_to_modifiy=[
            "WLL", "FLA", "FRA", "FRA_german_collaborationist", "FRA_syndicalist_france",
            "FRA_commune_france", "FRA_federation", "FRA_alt_blue", "FRA_classical_blue",
            "FRA_proto_facsism"
        ],
        saturation=0.75,
        brightness=0.82
    )

if __name__ == "__main__":
    main()