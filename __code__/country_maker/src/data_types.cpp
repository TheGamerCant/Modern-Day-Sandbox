#include "data_types.hpp"
#include <cmath>
#include <iomanip>
#include <sstream>

#include <iostream>

#include "functions.hpp"

ColourRGB::ColourRGB() : r(0), g(0), b(0) {}
ColourRGB::ColourRGB(const UnsignedInteger8 r, const UnsignedInteger8 g, const UnsignedInteger8 b) : r(r), g(g), b(b) {}
ColourRGB::ColourRGB(const String& str) : r(0), g(0), b(0) {
    Char* charArray = new Char[str.size() + 2];
    SizeT arraySize = 0;
    UnsignedInteger8 colour = 0;

    for (const auto& c : str) {
        if (colour > 2) break;

        if (CharIsNumber(c)) {
            charArray[arraySize++] = c;
        }
        else if (CharIsWhitespace(c) && (colour > 0 || arraySize > 0)) {
            charArray[arraySize++] = 0;
            switch (colour) {
                case 0:
                    r = std::stoi(String(charArray));
                    break;
                case 1:
                    g = std::stoi(String(charArray));
                    break;
                default:
                    b = std::stoi(String(charArray));
            }
            arraySize = 0;
            ++colour;
        }
        else if (colour > 0 || arraySize > 0) {
            FatalError("Bad character in ColourRGB intialisation string \"" + str + "\"");
        }
    }

    if (colour < 3 && arraySize > 0) {
        charArray[arraySize++] = 0;
        switch (colour) {
        case 0:
            r = std::stoi(String(charArray));
            break;
        case 1:
            g = std::stoi(String(charArray));
            break;
        default:
            b = std::stoi(String(charArray));
        }
    }

    delete[] charArray;
}
ColourRGB::ColourRGB(const ColourRGBA rgba) : r(rgba.r), g(rgba.g), b(rgba.b) {}
UnsignedInteger32 ColourRGB::ToInteger() {
    return (static_cast<UnsignedInteger32>(r) << 16) |
        (static_cast<UnsignedInteger32>(g) << 8) |
        (static_cast<UnsignedInteger32>(b));
}
const UnsignedInteger32 ColourRGB::ToInteger() const {
    return (static_cast<UnsignedInteger32>(r) << 16) |
        (static_cast<UnsignedInteger32>(g) << 8) |
        (static_cast<UnsignedInteger32>(b));
}
String ColourRGB::ToHex() {
    std::stringstream stream;
    stream << std::hex << ToInteger();
    return stream.str();
}
const String ColourRGB::ToHex() const {
    std::stringstream stream;
    stream << std::hex << ToInteger();
    return stream.str();
}

ColourRGBA::ColourRGBA() : r(0), g(0), b(0), a(255) {}
ColourRGBA::ColourRGBA(const UnsignedInteger8 r, const UnsignedInteger8 g, const UnsignedInteger8 b) : r(r), g(g), b(b), a(255) {}
ColourRGBA::ColourRGBA(const UnsignedInteger8 r, const UnsignedInteger8 g, const UnsignedInteger8 b, const UnsignedInteger8 a) : r(r), g(g), b(b), a(a) {}
ColourRGBA::ColourRGBA(const String& str) : r(0), g(0), b(0), a(255) {
    Char* charArray = new Char[str.size() + 2];
    SizeT arraySize = 0;
    UnsignedInteger8 colour = 0;

    for (const auto& c : str) {
        if (colour > 3) break;

        if (CharIsNumber(c)) {
            charArray[arraySize++] = c;
        }
        else if (CharIsWhitespace(c) && (colour > 0 || arraySize > 0)) {
            charArray[arraySize++] = 0;
            switch (colour) {
                case 0:
                    r = std::stoi(String(charArray));
                    break;
                case 1:
                    g = std::stoi(String(charArray));
                    break;
                case 2:
                    b = std::stoi(String(charArray));
                    break;
                default:
                    a = std::stoi(String(charArray));
            }
            arraySize = 0;
            ++colour;
        }
        else if (colour > 0 || arraySize > 0) {
            FatalError("Bad character in ColourRGBA intialisation string \"" + str + "\"");
        }
    }

    if (colour < 4 && arraySize > 0) {
        charArray[arraySize++] = 0;
        switch (colour) {
        case 0:
            r = std::stoi(String(charArray));
            break;
        case 1:
            g = std::stoi(String(charArray));
            break;
        case 2:
            b = std::stoi(String(charArray));
            break;
        default:
            a = std::stoi(String(charArray));
        }
    }

    delete[] charArray;
}
ColourRGBA::ColourRGBA(const ColourRGB rgb) : r(rgb.r), g(rgb.g), b(rgb.b), a(255) {}
UnsignedInteger32 ColourRGBA::ToInteger() {
    return (static_cast<UnsignedInteger32>(r) << 24) |
        (static_cast<UnsignedInteger32>(g) << 16) |
        (static_cast<UnsignedInteger32>(b) << 8) |
        (static_cast<UnsignedInteger32>(a));
}
const UnsignedInteger32 ColourRGBA::ToInteger() const {
    return (static_cast<UnsignedInteger32>(r) << 24) |
        (static_cast<UnsignedInteger32>(g) << 16) |
        (static_cast<UnsignedInteger32>(b) << 8) |
        (static_cast<UnsignedInteger32>(a));
}
String ColourRGBA::ToHex() {
    std::stringstream stream;
    stream << std::hex << ToInteger();
    return stream.str();
}
const String ColourRGBA::ToHex() const {
    std::stringstream stream;
    stream << std::hex << ToInteger();
    return stream.str();
}

DynamicCountry::DynamicCountry(): colour(), tag("") {}
DynamicCountry::DynamicCountry(
	const ColourRGB colour,
	const String& tag
): colour(colour), tag(tag) {}

CosmeticCountry::CosmeticCountry(): DynamicCountry(), localisation() {}
CosmeticCountry::CosmeticCountry(
	const ColourRGB colour,
	const String& tag,
	const HashMap<String, String>& localisation
): DynamicCountry(colour, tag), localisation(localisation) {}

Country::Country(): CosmeticCountry(), capital(0), elections_allowed(false), graphical_culture(""), ideology("") {}
Country::Country(
	const ColourRGB colour,
	const UnsignedInteger16 capital,
	const Boolean elections_allowed,
	const String& tag,
	const String& graphical_culture,
	const String& ideology,
	const HashMap<String, String>& localisation
): CosmeticCountry(colour, tag, localisation), capital(capital), elections_allowed(elections_allowed),
   graphical_culture(graphical_culture), ideology(ideology) {}

namespace {
	// Tries to peel a 3-char known tag + '_' off the front of `s`.
	Boolean TrySplitLeadingTag(const String& s, const Set<String>& tagSet, String& outTag, String& outRest) {
		constexpr SizeT kTagLength = 3;
		if (s.size() <= kTagLength || s[kTagLength] != '_') return false;
		String candidate = s.substr(0, kTagLength);
		if (!tagSet.count(candidate)) return false;
		outTag = candidate;
		outRest = s.substr(kTagLength + 1);
		return true;
	}
}

void CosmeticCountry::FormatLocalisation(
	const Vector<String>& ideologiesArray,
	const Set<String>& otherTags,
	const Vector<String>& autonomyLevels,
	Boolean useMacroIdeologies,
	const HashMap<String, Vector<String>>& macroIdeologies,
	Boolean printLocalisationLogs
) {
	static const Vector<String> suffixes = { "_ADJ", "_DEF", "" };

	if (useMacroIdeologies && !macroIdeologies.empty()) {
		HashMap<String, String> toAdd;
		Vector<String> toRemove;

		for (const auto& [key, value] : localisation) {
			Boolean matched = false;

			for (const auto& suffix : suffixes) {
				if (!suffix.empty() && !EndsWith(key, suffix)) continue;
				String body = suffix.empty() ? key : key.substr(0, key.size() - suffix.size());

				if (!StartsWith(body, tag + "_")) continue;
				String rest = body.substr(tag.size() + 1);

				String otherTag, afterOtherTag;
				if (TrySplitLeadingTag(rest, otherTags, otherTag, afterOtherTag)) {
					if (EndsWith(afterOtherTag, "_subject")) {
						String macroKey = afterOtherTag.substr(0, afterOtherTag.size() - String("_subject").size());
						if (auto it = macroIdeologies.find(macroKey); it != macroIdeologies.end()) {
							for (const auto& sub : it->second)
								toAdd[tag + "_" + otherTag + "_" + sub + "_subject" + suffix] = value;
							matched = true;
						}
					}
					if (!matched) {
						for (const auto& autonomyToken : autonomyLevels) {
							String autonomySuffix = "_" + autonomyToken;
							if (!EndsWith(afterOtherTag, autonomySuffix)) continue;
							String macroKey = afterOtherTag.substr(0, afterOtherTag.size() - autonomySuffix.size());
							if (auto it = macroIdeologies.find(macroKey); it != macroIdeologies.end()) {
								for (const auto& sub : it->second)
									toAdd[tag + "_" + otherTag + "_" + sub + autonomySuffix + suffix] = value;
								matched = true;
							}
							break;
						}
					}
				}

				if (!matched) {
					for (const auto& autonomyToken : autonomyLevels) {
						String autonomySuffix = "_" + autonomyToken;
						if (!EndsWith(rest, autonomySuffix)) continue;
						String macroKey = rest.substr(0, rest.size() - autonomySuffix.size());
						if (auto it = macroIdeologies.find(macroKey); it != macroIdeologies.end()) {
							for (const auto& sub : it->second)
								toAdd[tag + "_" + sub + autonomySuffix + suffix] = value;
							matched = true;
						}
						break;
					}
				}

				if (!matched) {
					if (auto it = macroIdeologies.find(rest); it != macroIdeologies.end()) {
						for (const auto& sub : it->second)
							toAdd[tag + "_" + sub + suffix] = value;
						matched = true;
					}
				}

				if (matched) break;
			}

			if (matched) toRemove.push_back(key);
		}

		for (const auto& [key, value] : toAdd)
			if (!localisation.count(key)) localisation[key] = value;

		for (const auto& key : toRemove)
			localisation.erase(key);
	}

	Set<String> ideologySet(ideologiesArray.begin(), ideologiesArray.end());

	auto isValidKey = [&](const String& rawKey) -> Boolean {
		for (const auto& suffix : suffixes) {
			if (!suffix.empty() && !EndsWith(rawKey, suffix)) continue;
			String body = suffix.empty() ? rawKey : rawKey.substr(0, rawKey.size() - suffix.size());

			if (body == tag) return true;

			if (StartsWith(body, tag + "_")) {
				String rest = body.substr(tag.size() + 1);

				if (rest == "subject") return true;
				if (ideologySet.count(rest)) return true;
				if (std::find(autonomyLevels.begin(), autonomyLevels.end(), rest) != autonomyLevels.end())
					return true;

				String otherTag, afterOtherTag;
				if (TrySplitLeadingTag(rest, otherTags, otherTag, afterOtherTag)) {
					if (afterOtherTag == "subject") return true;
					if (std::find(autonomyLevels.begin(), autonomyLevels.end(), afterOtherTag) != autonomyLevels.end())
						return true;

					if (EndsWith(afterOtherTag, "_subject")) {
						String ideologyPart = afterOtherTag.substr(0, afterOtherTag.size() - String("_subject").size());
						if (ideologySet.count(ideologyPart)) return true;
					}
					for (const auto& autonomyToken : autonomyLevels) {
						String autonomySuffix = "_" + autonomyToken;
						if (EndsWith(afterOtherTag, autonomySuffix)) {
							String ideologyPart = afterOtherTag.substr(0, afterOtherTag.size() - autonomySuffix.size());
							if (ideologySet.count(ideologyPart)) return true;
						}
					}
				}

				for (const auto& autonomyToken : autonomyLevels) {
					String autonomySuffix = "_" + autonomyToken;
					if (EndsWith(rest, autonomySuffix)) {
						String ideologyPart = rest.substr(0, rest.size() - autonomySuffix.size());
						if (ideologySet.count(ideologyPart)) return true;
					}
				}
			}

			String countryPrefix = "COUNTRY_" + tag + "_";
			if (StartsWith(body, countryPrefix)) {
				String autonomyPart = body.substr(countryPrefix.size());
				if (std::find(autonomyLevels.begin(), autonomyLevels.end(), autonomyPart) != autonomyLevels.end())
					return true;
			}
		}
		return false;
	};

	if (printLocalisationLogs) {
		for (const auto& [key, value] : localisation) {
			if (!isValidKey(key)) {
				std::cout << "Warning: localisation key '" << key << "' for tag " << tag << " doesn't match any recognised pattern, writing it as-is.\n";
			}
		}
	}
}