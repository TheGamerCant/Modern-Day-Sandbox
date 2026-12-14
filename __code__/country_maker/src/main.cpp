// g++ src/*.cpp -std=c++20 -static -O3 -o country_maker.exe
// g++ src/*.cpp -std=c++20 -O3 -o country_maker_mac

#include <fstream>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#else
#include <locale>
#include <iostream>
#endif

#include "functions.hpp"
#include "data_types.hpp"

#include "json.hpp"
using json = nlohmann::json;

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

const Set<String> graphicalCultures { "western_european", "eastern_european", "asian", "southamerican", "middle_eastern", "african", "commonwealth", "sami" };

void LoadIdeologies(const Path& modDirectory, Vector<String>& ideologiesArray, Vector<String>& subIdeologiesArray) {
	Vector<Path> ideologyFiles = GetGameFiles(modDirectory, "common/ideologies", ".txt");
	
	for (const auto& file : ideologyFiles) {
		//Allow for multiple ideology = {} definitions in the same file
		HashMap<String, Vector<String>> fileLvlOne = ParseStringForPairsMapRepeat(LoadFileToString(file.string()));
		
		if (fileLvlOne.find("ideologies") == fileLvlOne.end()) { continue; }
		
		for (const auto& fileStr : fileLvlOne.at("ideologies")) {
			HashMap<String, String> fileLvlTwo = ParseStringForPairsMapUnique(fileStr);
			
			for (const auto& [ideology, data] : fileLvlTwo) {
				ideologiesArray.push_back(ideology);

			    HashMap<String, String> fileLvlThree = ParseStringForPairsMapUnique(data);
			    if (fileLvlThree.find("types") == fileLvlThree.end()) { continue; }

                HashMap<String, String> fileLvlFour = ParseStringForPairsMapUnique(fileLvlThree.at("types"));

                for (const auto& [sub_ideology, sub_ideology_data] : fileLvlFour) {
                    subIdeologiesArray.push_back(sub_ideology);
                }
			}
		}
	}
}

Vector<String> LoadAutonomies(const Path& modDirectory) {
	Vector<String> autonomies{};
	Vector<Path> autonomyFiles = GetGameFiles(modDirectory, "common/autonomous_states", ".txt");

	for (const auto& file : autonomyFiles) {
		//Allow for multiple autonomy_state = {} definitions in the same file
		HashMap<String, Vector<String>> fileLvlOne = ParseStringForPairsMapRepeat(LoadFileToString(file.string()));

		if (fileLvlOne.find("autonomy_state") == fileLvlOne.end()) { continue; }

		for (const auto& str : fileLvlOne.at("autonomy_state")) {
			HashMap<String, String> fileLvlTwo = ParseStringForPairsMapUnique(str);

			for (const auto& [key, value] : fileLvlTwo) {
				if (key == "id") {
				    autonomies.push_back(value);
				    break;
				}
			}
		}
	}

	return autonomies;
}

struct SystemSingleton {
	Boolean printCountryLogs = false;
	Boolean printLocalisationLogs = false;
	Boolean printHistoryLogs = false;
	Boolean printFlagLogs = false;
	Boolean writeFlags = false;
	Boolean createFlagsForEveryIdeology = false;
	Boolean createFlagsForSomeIdeologies = false;
	Boolean useMacroIdeologies = false;
	Vector<String> forceGenerateFlagsVector {};
	HashMap<String, Vector<String>> macroIdeologies {};
};

SystemSingleton handleSystem(const json& systemJson, const Vector<String>& ideologiesArray) {
	if (!systemJson.contains("flags") || !systemJson["flags"].is_object()) { FatalError("Missing or invalid 'flags' object"); }
	
	const json& f = systemJson["flags"];
    SystemSingleton systemValues;

    // --- Boolean fields ---
    auto getBool = [&](const Char* key) -> bool {
        if (f.contains(key) && f[key].is_boolean()) {
			return f[key].get<bool>();
		}
		
		return false;
    };

    systemValues.printCountryLogs = getBool("print_country_logs");
    systemValues.printLocalisationLogs = getBool("print_localisation_logs");
    systemValues.printHistoryLogs = getBool("print_history_logs");
    systemValues.printFlagLogs = getBool("print_flag_logs");
    systemValues.writeFlags = getBool("write_flags");
    systemValues.createFlagsForEveryIdeology = getBool("create_flags_for_every_ideology");
    systemValues.useMacroIdeologies = getBool("use_macro_ideologies");
	
	if (systemValues.useMacroIdeologies && f.contains("macro_ideologies")) {
        const json& macro = f["macro_ideologies"];
        if (!macro.is_object())
            FatalError("'macro_ideologies' must be an object");

        for (const auto& [key, val] : macro.items()) {
            if (!val.is_array())
                FatalError("Ideology list for '" + key + "' must be an array");

            Vector<String> ideologies;
            for (const auto& ideology : val) {
                if (!ideology.is_string())
                    FatalError("Ideology entry in '" + key + "' must be a string");
				
				String ideologyString = ideology.get<String>();
				
				if (std::find(ideologiesArray.begin(), ideologiesArray.end(), ideologyString) == ideologiesArray.end())
					FatalError(ideologyString + " is not a valid ideology");
					
				
                ideologies.push_back(ideologyString);
            }
            systemValues.macroIdeologies[key] = std::move(ideologies);
        }
    }
	
	if (f.contains("force_generate_flags_for") && f["force_generate_flags_for"].is_array()) { 
		const json& forceIdeologies = f["force_generate_flags_for"];
		
		for (const auto& ideology : forceIdeologies) {
			if (!ideology.is_string()) {
				FatalError("Ideology entry in 'force_generate_flags_for' must be a string");
			}
			
			String ideologyString = ideology.get<String>();
				
			if (std::find(ideologiesArray.begin(), ideologiesArray.end(), ideologyString) == ideologiesArray.end())
				FatalError(ideologyString + " is not a valid ideology");
				
			systemValues.createFlagsForSomeIdeologies = true;
			systemValues.forceGenerateFlagsVector.push_back(ideologyString);
		}
	}
	
	return systemValues;
}

Boolean HasValidRgbValues(const json& country) {
	if (
		!country.contains("red") || !country["red"].is_number_integer() ||
		!country.contains("green") || !country["green"].is_number_integer() ||
		!country.contains("blue") || !country["blue"].is_number_integer()
	) {
		return false;
	}
	
	return true;
}

Boolean IsValidCountry(const json& country, const String& base_ideology) {
	if (!country.contains("tag") || !country["tag"].is_string()) {
		return false;
	}
	String tag = country["tag"].get<String>();
	if (!IsValidTag(tag)) {
		std::cout << tag << " is not a valid tag, skipping country.\n";
		return false;
	}
	
	if (!HasValidRgbValues(country)) {
		std::cout << tag << " does not have valid red-green-blue values, skipping country.\n";
		return false;
	}
	
	if (!country.contains("capital") || !country["capital"].is_number_integer()) {
		std::cout << tag << " does not have a valid capital, skipping country.\n";
		return false;
	}
	if (!country.contains("ideology") || !country["ideology"].is_string()) {
		std::cout << tag << " does not have an ideology, will default to" << base_ideology << ".\n";
	}
	if (!country.contains("elections_allowed") || !country["elections_allowed"].is_string()) {
		std::cout << tag << " does not have a valid entry for elections_allowed, will default to no.\n";
	}
	
	return true;
}

struct CosmeticTagData {
	String cosmeticTag;
	String requirements;
};

// Returns true and populates `out` if v is a valid string->string object
Boolean TryGetStringMap(const json& v, HashMap<String, String>& out) {
    if (!v.is_object()) return false;
    for (const auto& [key, val] : v.items()) {
        if (!val.is_string()) return false;
        out[key] = val.get<String>();
    }
    return true;
}

void WriteCountryFiles(
	const Path& modDirectory,
	Boolean printLogs,
	const Vector<Country>& countriesArray, 
	const Vector<CosmeticCountry>& cosmeticCountriesArray, 
	const Vector<DynamicCountry>& dynamicCountriesArray 
) {
	Path countryTagsPath = modDirectory / "common/country_tags";
	if (std::filesystem::exists(countryTagsPath) && std::filesystem::is_directory(countryTagsPath)) { ForceRemoveAll(countryTagsPath); }
	std::filesystem::create_directory(countryTagsPath);
	
	UnsignedInteger32 graphicalCulturesCount = graphicalCultures.size();
	UnsignedInteger32 cosmeticCountriesCount = cosmeticCountriesArray.size();
	UnsignedInteger32 dynamicCountriesCount = dynamicCountriesArray.size();
	UnsignedInteger32 setFilesCount = (dynamicCountriesCount == 0) ? 3 : 4;
	UnsignedInteger32 filesCount = graphicalCulturesCount + dynamicCountriesCount + setFilesCount;
	
	if (printLogs) {
		PrintProgressBar(1, filesCount, "Writing Country Files:");
	}
	
	std::ofstream countriesTxtOutFile(countryTagsPath / "00_countries.txt", std::ios::binary);
	for (const auto country : countriesArray) {
		countriesTxtOutFile << country.tag << " = \"countries/" << country.graphical_culture << ".txt\"\r\n";
	}
	countriesTxtOutFile.close();
	
	if (dynamicCountriesArray.size() > 0) {
		if (printLogs) {
			PrintProgressBar(2, filesCount, "Writing Country Files:");
		}
		
		std::ofstream dynamicCountriesOutFile(countryTagsPath / "zz_dynamic_countries.txt", std::ios::binary);
		dynamicCountriesOutFile << "dynamic_tags = yes\r\n\r\n";
		for (const auto dynamicCountry : dynamicCountriesArray) {
			dynamicCountriesOutFile << dynamicCountry.tag << " = \"countries/dynamic/" << dynamicCountry.tag << ".txt\"\r\n";
		}
		dynamicCountriesOutFile.close();
	}
	
	Path countriesPath = modDirectory / "common/countries";
	Path dynamicCountriesPath = countriesPath / "dynamic";
	if (std::filesystem::exists(countriesPath) && std::filesystem::is_directory(countriesPath)) { ForceRemoveAll(countriesPath); }
	std::filesystem::create_directory(countriesPath);
	std::filesystem::create_directory(dynamicCountriesPath);
	
	SizeT graphicalCultureIndex = 0;
	for (const auto& graphicalCulture : graphicalCultures) {
		if (printLogs) {
			PrintProgressBar(setFilesCount - 1 + graphicalCultureIndex, filesCount, "Writing Country Files:");
		}
		
		std::ofstream graphicalCultureFile(countriesPath / String(graphicalCulture + ".txt"), std::ios::binary);
		
		graphicalCultureFile << std::format("graphical_culture = {0}_gfx\r\ngraphical_culture_2d = {0}_2d", graphicalCulture);
		
		graphicalCultureFile.close();
		graphicalCultureIndex++;
	}
	
	if (dynamicCountriesArray.size() > 0) {
		for (SizeT i = 0; i < dynamicCountriesArray.size(); i++) {
			if (printLogs) {
				PrintProgressBar(setFilesCount - 1 + i + graphicalCulturesCount, filesCount, "Writing Country Files:");
			}
			
			std::ofstream dynamicCountryFile(dynamicCountriesPath / String(dynamicCountriesArray[i].tag + ".txt"), std::ios::binary);
			dynamicCountryFile << "color = rgb { " << std::to_string(dynamicCountriesArray[i].colour.r) << " " << std::to_string(dynamicCountriesArray[i].colour.g)  << 
			" " << std::to_string(dynamicCountriesArray[i].colour.b) << " }";
			dynamicCountryFile.close();
		}
	}
	
	if (printLogs) {
		PrintProgressBar(filesCount - 1, filesCount, "Writing Country Files:");
	}
	std::ofstream countryColoursFile(countriesPath / "colors.txt", std::ios::binary);
	countryColoursFile << "#reload countrycolors\r\n\r\n";
	for (const auto& country : countriesArray) {
		countryColoursFile << country.tag << " = {\r\n\tcolor = rgb { " << std::to_string(country.colour.r) << " " << std::to_string(country.colour.g) << " " <<
		std::to_string(country.colour.b) << " }\r\n\tcolor_ui = rgb { " << std::to_string(country.colour.r) << " " << std::to_string(country.colour.g) << " " <<
		std::to_string(country.colour.b) << " }\r\n}\r\n";
	}
	countryColoursFile.close();
	
	if (printLogs) {
		PrintProgressBar(filesCount , filesCount, "Writing Country Files:");
	}
	std::ofstream cosmeticTagsFile(countriesPath / "cosmetic.txt", std::ios::binary);
	for (const auto& cosmetic_country : cosmeticCountriesArray) {
		cosmeticTagsFile << cosmetic_country.tag << " = {\r\n\tcolor = rgb { " << std::to_string(cosmetic_country.colour.r) << " " << std::to_string(cosmetic_country.colour.g) + " " <<
		std::to_string(cosmetic_country.colour.b) << " }\r\n\tcolor_ui = rgb { " << std::to_string(cosmetic_country.colour.r) << " " << std::to_string(cosmetic_country.colour.g) + " " << 
		std::to_string(cosmetic_country.colour.b) << " }\r\n}\r\n";
	}
	cosmeticTagsFile.close();
}

void WriteLocalisationFiles(
	const Path& modDirectory,
	Boolean printLogs,
	const Vector<Country>& countriesArray, 
	const Vector<CosmeticCountry>& cosmeticCountriesArray
) {
	if (printLogs) {
		PrintProgressBar(1 , 2, "Writing Localisation Files:");
	}
	std::ofstream countriesLocalisationFile(modDirectory / "localisation/english/countries_l_english.yml", std::ios::binary);
	countriesLocalisationFile << "\xEF\xBB\xBF" << "l_english: ";
	for (const auto& country : countriesArray) {
		for (const auto& [loc_key, loc_value] : country.localisation) {
			countriesLocalisationFile << "\r\n " << loc_key << ": \"" << loc_value << "\"";
		}
	}
	countriesLocalisationFile.close();
	
	
	if (printLogs) {
		PrintProgressBar(2 , 2, "Writing Localisation Files:");
	}
	std::ofstream cosmeticCountryLocalisationFile(modDirectory / "localisation/english/countries_cosmetic_l_english.yml", std::ios::binary);
	cosmeticCountryLocalisationFile << "\xEF\xBB\xBF" << "l_english: ";
	for (const auto& cosmeticCountry : cosmeticCountriesArray) {
		for (const auto& [loc_key, loc_value] : cosmeticCountry.localisation) {
			cosmeticCountryLocalisationFile << "\r\n " << loc_key << ": \"" << loc_value << "\"";
		}
	}
	cosmeticCountryLocalisationFile.close();
}

void WriteHistoryFiles(
	const Path& modDirectory,
	Boolean printLogs,
	const Vector<Country>& countriesArray
) {
	Path historyCountriesPath = modDirectory / "history/countries";
	
	Set<String> existingHistoryFiles;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(historyCountriesPath)) {
        if (entry.path().extension() == ".txt") {
            String stem = entry.path().stem().string();
            if (stem.size() >= 3) {
                existingHistoryFiles.insert(stem.substr(0, 3));
			}
        }
    }
	
	Vector<const Country*> countriesToWrite;
    for (const auto& country : countriesArray) {
        if (!existingHistoryFiles.count(country.tag)) {
            countriesToWrite.push_back(&country);
		}
	}
	
	const SizeT countriesToWriteSize = countriesToWrite.size();
	
	for (int i = 0; i < countriesToWriteSize; i++) {
        const Country& country = *countriesToWrite[i];

        if (printLogs) {
            PrintProgressBar(i + 1, countriesToWriteSize, "Writing History Files:");
		}

        Path historyFilePath;
        auto loc_it = country.localisation.find(country.tag);
        if (loc_it != country.localisation.end()) {
            historyFilePath = historyCountriesPath / (country.tag + " - " + loc_it->second + ".txt");
		}
        else {
            historyFilePath = historyCountriesPath / (country.tag + ".txt");
		}
		
		String electionsAllowed = (country.elections_allowed) ? "yes" : "no";

        // --- Write file ---
        std::ofstream f(historyFilePath, std::ios::binary);
        f << "\xEF\xBB\xBF";
        f << "capital = " << country.capital << "\r\n\r\nset_popularities = {\r\n\t" << country.ideology
          << " = 100\r\n}\r\n\r\nset_politics = {\r\n\truling_party = " << country.ideology
          << "\r\n\tlast_election = \"1936.1.1\"\r\n\telection_frequency = 48\r\n\telections_allowed = " << electionsAllowed << "\r\n}";
		 f.close();
    }
}

void WriteFlagFiles(
    const Path& modDirectory,
    Boolean printLogs,
    Boolean useMacroIdeologies,
    Boolean createFlagsForEveryIdeology,
    Boolean createFlagsForSomeIdeologies,
    const HashMap<String, Vector<String>>& macroIdeologies,
    const Vector<Country>& countriesArray,
    const Vector<CosmeticCountry>& cosmeticCountriesArray,
    const Vector<String>& ideologiesArray,
    const Vector<String>& forceGenerateFlagsVector
){
    Path gameFlagsPath = modDirectory / "gfx/flags";
    ForceRemoveAll(gameFlagsPath);
    std::filesystem::create_directories(gameFlagsPath / "medium");
    std::filesystem::create_directories(gameFlagsPath / "small");
	
	Vector<Path> localFlagFiles{};
	Vector<String> imgFileTypes = { ".png", ".bmp", ".jpeg", ".jpg", ".tga" };
	for (const auto& file : std::filesystem::directory_iterator("flags")) {
		if (file.is_regular_file() && std::find(imgFileTypes.begin(), imgFileTypes.end(), file.path().extension()) != imgFileTypes.end()) {
			localFlagFiles.emplace_back(file.path());
		}
	}

    // --- Build tags ---
    Vector<String> tags;
    for (const auto& country : countriesArray)
        tags.push_back(country.tag);

    Vector<String> cosmeticTags;
    for (const auto& country : cosmeticCountriesArray)
        cosmeticTags.push_back(country.tag);

    Set<String> cosmeticTagsSet(cosmeticTags.begin(), cosmeticTags.end());
    tags.insert(tags.end(), cosmeticTags.begin(), cosmeticTags.end());

    // --- Build all_possible_flags ---
    Set<String> allPossibleFlags;
    for (const auto& tag : tags) {
        allPossibleFlags.insert(tag);
        for (const auto& ideology : ideologiesArray)
            allPossibleFlags.insert(tag + "_" + ideology);
    }

    // --- Build tag_to_flag_file ---
    HashMap<String, Path> tagToFlagFile;
    for (const auto& p : localFlagFiles)
        tagToFlagFile[p.stem().string()] = p;

    // --- Handle macro ideologies ---
    if (useMacroIdeologies) {
        Set<String> allPossibleMacroFlags;
        for (const auto& tag : tags)
            for (const auto& [macroKey, _] : macroIdeologies)
                allPossibleMacroFlags.insert(tag + "_" + macroKey);

        HashMap<String, Path> existingMacroFlags;
        for (const auto& [key, value] : tagToFlagFile)
            if (allPossibleMacroFlags.count(key))
                existingMacroFlags[key] = value;

        HashMap<String, Path> newFlags;
        for (const auto& [key, value] : existingMacroFlags) {
            for (const auto& [flagEnd, flagReplaceList] : macroIdeologies) {
                if (EndsWith(key, "_" + flagEnd)) {
                    for (const auto& subIdeologyEnd : flagReplaceList) {
                        String newKey = rSplitHead(key, "_" + flagEnd) + "_" + subIdeologyEnd;
                        newFlags[newKey] = value;
                    }
                    break;
                }
            }
        }

        for (const auto& [key, value] : newFlags)
            if (!tagToFlagFile.count(key))
                tagToFlagFile[key] = value;

        for (const auto& [key, _] : existingMacroFlags)
            tagToFlagFile.erase(key);
    }

    // --- Validate flags and expand ideologies ---
    for (const auto& tag : tags) {
        if (cosmeticTagsSet.count(tag))
            continue;

        bool allIdeologiesPresent = std::all_of(ideologiesArray.begin(), ideologiesArray.end(),
            [&](const String& ideology) { return tagToFlagFile.count(tag + "_" + ideology); });

        if (allIdeologiesPresent)
            continue;

        if (!tagToFlagFile.count(tag))
            throw std::runtime_error(tag + " does not have a default flag.");

        if (createFlagsForEveryIdeology) {
            for (const auto& ideology : ideologiesArray)
                if (!tagToFlagFile.count(tag + "_" + ideology))
                    tagToFlagFile[tag + "_" + ideology] = tagToFlagFile.at(tag);

            tagToFlagFile.erase(tag);
        }
        else if (createFlagsForSomeIdeologies) {
            for (const auto& ideology : forceGenerateFlagsVector)
                if (!tagToFlagFile.count(tag + "_" + ideology))
                    tagToFlagFile[tag + "_" + ideology] = tagToFlagFile.at(tag);
        }
    }

    // --- Filter to valid flags only ---
    {
        HashMap<String, Path> filtered;
        for (const auto& [key, value] : tagToFlagFile)
            if (allPossibleFlags.count(key))
                filtered[key] = value;
        tagToFlagFile = std::move(filtered);
    }

    // --- Build flag_to_tag_list (invert the map) ---
    // Maps source flag path -> list of tag stems that should use it
    HashMap<String, Vector<String>> flagToTagList;
    for (const auto& [key, value] : tagToFlagFile)
        flagToTagList[value.string()].push_back(key);

    // --- Write flags ---
    int total = static_cast<int>(flagToTagList.size());
    int index = 0;

    for (const auto& [flagPathStr, tagsList] : flagToTagList) {
        if (printLogs)
            PrintProgressBar(++index, total, "Writing Flags:", "Complete", 1, 50);

        // --- Load source image ---
        int srcW, srcH, srcChannels;
        unsigned char* srcPixels = stbi_load(flagPathStr.c_str(), &srcW, &srcH, &srcChannels, 4);
        if (!srcPixels) {
            std::cerr << "Failed to load flag: " << flagPathStr << " — " << stbi_failure_reason() << "\n";
            continue;
        }
        srcChannels = 4; // we forced RGBA

        // --- Resize to standard sizes ---
        // Large: 82x52, Medium: 41x26, Small: 10x7
        auto resizeImage = [&](int dstW, int dstH) -> Vector<unsigned char> {
			Vector<unsigned char> dst(dstW * dstH * 4);
			stbir_resize_uint8_linear(
				srcPixels, srcW, srcH, 0,   // input:  pixels, w, h, stride
				dst.data(), dstW, dstH, 0,  // output: pixels, w, h, stride
				STBIR_RGBA
			);
			return dst;
		};

        Vector<unsigned char> largePx  = resizeImage(82, 52);
        Vector<unsigned char> mediumPx = resizeImage(41, 26);
        Vector<unsigned char> smallPx  = resizeImage(10,  7);

        stbi_image_free(srcPixels);

        // --- Write default tag (last in list, matching Python's tags_list[-1] then pop) ---
        Vector<String> tagsListCopy = tagsList;
        String defaultTag = tagsListCopy.back();
        tagsListCopy.pop_back();

        auto writeTGA = [&](const Vector<unsigned char>& pixels, int w, int h, const Path& path) {
            if (!stbi_write_tga(path.string().c_str(), w, h, 4, pixels.data()))
                std::cerr << "Failed to write TGA: " << path << "\n";
        };

        Path defaultLargePath  = gameFlagsPath          / (defaultTag + ".tga");
        Path defaultMediumPath = gameFlagsPath / "medium" / (defaultTag + ".tga");
        Path defaultSmallPath  = gameFlagsPath / "small"  / (defaultTag + ".tga");

        writeTGA(largePx,  82, 52, defaultLargePath);
        writeTGA(mediumPx, 41, 26, defaultMediumPath);
        writeTGA(smallPx,  10,  7, defaultSmallPath);

        // --- Copy to remaining tags ---
        std::error_code ec;
        for (const auto& tag : tagsListCopy) {
            std::filesystem::copy_file(defaultLargePath,  gameFlagsPath          / (tag + ".tga"), std::filesystem::copy_options::overwrite_existing, ec);
            std::filesystem::copy_file(defaultMediumPath, gameFlagsPath / "medium" / (tag + ".tga"), std::filesystem::copy_options::overwrite_existing, ec);
            std::filesystem::copy_file(defaultSmallPath,  gameFlagsPath / "small"  / (tag + ".tga"), std::filesystem::copy_options::overwrite_existing, ec);
        }
    }
}

void WriteDynamicCostmeticTagFiles(
    const Path& modDirectory,
	const HashMap<String, Vector<CosmeticTagData>>& dynamicCosmeticTagsMap
) {
	std::ofstream countryColoursFile(modDirectory / "common/on_actions/FFTF_cosmetic_tag_on_actions.txt", std::ios::binary);
	countryColoursFile << "on_actions = {\r\n";
	
	for (const auto& [tag, cosmeticTags] : dynamicCosmeticTagsMap) {
		countryColoursFile << std::format("\ton_weekly_{0} = {{\r\n\t\teffect = {{\r\n", tag);
		String ifPrefix = "";
		for (const auto& [cosmeticTag, requirements] : cosmeticTags) {
			countryColoursFile << std::format("\t\t\t{0}if = {{\r\n\t\t\t\tlimit = {{ {1} }}\r\n\t\t\t\tset_cosmetic_tag = {2}\r\n\t\t\t}}\r\n", ifPrefix, requirements, cosmeticTag);
			
			ifPrefix = "else_";
		}
		countryColoursFile << "\t\t\telse = { drop_cosmetic_tag = yes }\r\n\t\t}\r\n\t}\r\n";
	}
	countryColoursFile << "}";
	
	countryColoursFile.close();
}
	

void LoadCountries(
    Vector<Country>& countriesArray,
	Vector<CosmeticCountry>& cosmeticCountriesArray,
	Vector<DynamicCountry>& dynamicCountriesArray,
	HashMap<String, Vector<CosmeticTagData>>& dynamicCosmeticTagsMap,
	Set<String>& regularTagsSet,
	const Vector<String>& ideologiesArray,
	const json& countriesJson,
	const SystemSingleton& systemData
) {
    const String baseIdeology = ideologiesArray[0];

    if (countriesJson.contains("countries") && countriesJson["countries"].is_array()) {
		const json& countries = countriesJson["countries"];

		countriesArray.reserve(countries.size());

		for (const auto& country : countries) {
			if (!IsValidCountry(country, baseIdeology)) { continue; }

			String tag = country["tag"].get<String>();

			String ideology = baseIdeology;
			if (country.contains("ideology") && country["ideology"].is_string()) { ideology = country["ideology"]; }
			
			String graphicCulture = "western_european";
			if (country.contains("ideology") && country["graphical_culture"].is_string() && graphicalCultures.contains(country["graphical_culture"].get<String>())) { 
				graphicCulture = country["graphical_culture"].get<String>(); 
			}
			else {
				std::cout << country["graphical_culture"].get<String>()  << " is not a valid graphical culture, defaulting to 'western_european'\n";
			}

			HashMap<String, String> localisationMap {};
			if (country.contains("localisation")) {
				Boolean validMap = TryGetStringMap(country["localisation"], localisationMap);

				if (!validMap) {
					localisationMap.clear();
				}
			}

            regularTagsSet.insert(tag);

			countriesArray.emplace_back(
				ColourRGB(country["red"].get<UnsignedInteger8>(), country["green"].get<UnsignedInteger8>(), country["blue"].get<UnsignedInteger8>()),
				country["capital"].get<UnsignedInteger16>(),
				GetBoolFromYesNoDefaultNo(country["elections_allowed"].get<String>()),
				tag,
				graphicCulture,
				ideology,
				localisationMap
			);
		}
	}
	if (countriesJson.contains("cosmetic_countries") && countriesJson["cosmetic_countries"].is_array()) {
		const json& cosmeticCountries = countriesJson["cosmetic_countries"];

		cosmeticCountriesArray.reserve(cosmeticCountries.size());

		for (const auto& cosmeticCountry : cosmeticCountries) {
			if (!cosmeticCountry.contains("tag") || !cosmeticCountry["tag"].is_string()) {
				continue;
			}

			String tag = cosmeticCountry["tag"].get<String>();

			if (!HasValidRgbValues(cosmeticCountry)) {
				std::cout << tag << " does not have valid red-green-blue values, skipping country\n";
				continue;
			}

			HashMap<String, String> localisationMap {};
			if (cosmeticCountry.contains("localisation")) {
				Boolean validMap = TryGetStringMap(cosmeticCountry["localisation"], localisationMap);

				if (!validMap) {
					localisationMap.clear();
				}
			}

			cosmeticCountriesArray.emplace_back(
				ColourRGB(cosmeticCountry["red"].get<UnsignedInteger8>(), cosmeticCountry["green"].get<UnsignedInteger8>(), cosmeticCountry["blue"].get<UnsignedInteger8>()),
				tag,
				localisationMap
			);
			
			if (!cosmeticCountry.contains("original_tag") || !cosmeticCountry["original_tag"].is_string() || 
				!cosmeticCountry.contains("requirements") || !cosmeticCountry["requirements"].is_string()) {
				continue;
			}
			
			String originalTag = cosmeticCountry["original_tag"].get<String>();
			String requirements = cosmeticCountry["requirements"].get<String>();
			
			if (!regularTagsSet.contains(originalTag)) {
				std::cout << std::format("Cosmetic tag 'original_tag' {0} is not a valid tag, skipping this entry\n", originalTag);
				continue;
			}
			
			if (dynamicCosmeticTagsMap.contains(originalTag)) {
				dynamicCosmeticTagsMap[originalTag].emplace_back(tag, requirements);
			}
			else {
				dynamicCosmeticTagsMap[originalTag] = Vector<CosmeticTagData>{ CosmeticTagData{ tag, requirements } };
			}
		}
	}
	if (countriesJson.contains("dynamic_countries") && countriesJson["dynamic_countries"].is_array()) {
		const json& dynamicCountries = countriesJson["dynamic_countries"];

		dynamicCountriesArray.reserve(dynamicCountries.size());

		for (const auto& dynamicCountry : dynamicCountries) {
			if (!dynamicCountry.contains("tag") || !dynamicCountry["tag"].is_string()) {
				continue;
			}

			String tag = dynamicCountry["tag"].get<String>();

			if (!IsValidTag(tag)) {
				std::cout << tag << " is not a valid tag, skipping country\n.";
				continue;
			}

			if (!HasValidRgbValues(dynamicCountry)) {
				std::cout << tag << " does not have valid red-green-blue values, skipping country\n.";
				continue;
			}

			dynamicCountriesArray.emplace_back(
				ColourRGB(dynamicCountry["red"].get<UnsignedInteger8>(), dynamicCountry["green"].get<UnsignedInteger8>(), dynamicCountry["blue"].get<UnsignedInteger8>()),
				tag
			);
		}
	}
}

int main() {
#ifdef _WIN32
	SetConsoleOutputCP(CP_UTF8);
#else
	std::cout.imbue(std::locale("en_US.UTF-8"));
#endif

	stbi_write_tga_with_rle = 0;

	//Get the mod directory
	Path modDirectory = std::filesystem::current_path().parent_path().parent_path();
	
	//Load the ideologies
	Vector<String> ideologiesArray{}, subIdeologiesArray{};
	LoadIdeologies(modDirectory, ideologiesArray, subIdeologiesArray);

	//Load autonomy levels
	Vector<String> autonomiesArray = LoadAutonomies(modDirectory);
	
	//Load the JSON
	std::ifstream file("countries.json");
    json countriesJson = json::parse(file);
	
	SystemSingleton systemData = handleSystem(countriesJson, ideologiesArray);
	
	Vector<Country> countriesArray{};
	Vector<CosmeticCountry> cosmeticCountriesArray{};
	Vector<DynamicCountry> dynamicCountriesArray{};

	Set<String> regularTagsSet{};
	
	// Key = Tag
	// Value = Cosmetic tag & requirements
	HashMap<String, Vector<CosmeticTagData>> dynamicCosmeticTagsMap;

    LoadCountries(countriesArray, cosmeticCountriesArray, dynamicCountriesArray, dynamicCosmeticTagsMap, regularTagsSet, ideologiesArray, countriesJson, systemData);

    for (auto& country: countriesArray) {
        country.FormatLocalisation(ideologiesArray, regularTagsSet, autonomiesArray, systemData.useMacroIdeologies, systemData.macroIdeologies, systemData.printLocalisationLogs);
    }
    for (auto& cosmeticCountry: cosmeticCountriesArray) {
        cosmeticCountry.FormatLocalisation(ideologiesArray, regularTagsSet, autonomiesArray, systemData.useMacroIdeologies, systemData.macroIdeologies, systemData.printLocalisationLogs);
    }

	WriteCountryFiles(modDirectory, systemData.printCountryLogs, countriesArray, cosmeticCountriesArray, dynamicCountriesArray);
	WriteLocalisationFiles(modDirectory, systemData.printLocalisationLogs, countriesArray, cosmeticCountriesArray);
	WriteHistoryFiles(modDirectory, systemData.printHistoryLogs, countriesArray);
	
	WriteDynamicCostmeticTagFiles(modDirectory, dynamicCosmeticTagsMap);
	
	if (systemData.writeFlags) {
		WriteFlagFiles(
			modDirectory,
			systemData.printFlagLogs,
			systemData.useMacroIdeologies,
			systemData.createFlagsForEveryIdeology,
			systemData.createFlagsForSomeIdeologies,
			systemData.macroIdeologies,
			countriesArray,
			cosmeticCountriesArray,
			ideologiesArray,
			systemData.forceGenerateFlagsVector
		);
	}
	
	return 0;
}
