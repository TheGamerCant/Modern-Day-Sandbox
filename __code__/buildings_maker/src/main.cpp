// g++ src/*.cpp -std=c++20 -static -O3 -o buildings_maker.exe
// g++ src/*.cpp -std=c++20 -O3 -o buildings_maker_mac

#include <fstream>
#include <iostream>
#include <algorithm>
#include <cmath>

#include "data_types.hpp"
#include "functions.hpp"

#include "json.hpp"
using json = nlohmann::json;

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

void LoadDataFromJson(const String& jsonPath, Path& vanillaDirectory, Vector<UnsignedInteger16>& statesToRunOn, Boolean& sortBuildingsFile, Vector<String>& presetLines,
    Boolean& generateBuildings, Boolean& generateUnitstacks, Vector<UnsignedInteger16>& unitstackProvinces, Vector<String>& presetUnitstackLines) {
    std::ifstream file(jsonPath);
    json inputsJson = json::parse(file);

	if (!inputsJson.contains("game_directory") || !inputsJson["game_directory"].is_string()) {
	    FatalError("Missing or invalid 'game_directory' in " + jsonPath);
	}

	vanillaDirectory = Path(inputsJson.at("game_directory"));

	if (!std::filesystem::exists(vanillaDirectory) || !std::filesystem::is_directory(vanillaDirectory)) {
	    FatalError("The given game directory " + vanillaDirectory.string() + " does not exist");
	}

	if (inputsJson.contains("states") && inputsJson["states"].is_array()) {
	    statesToRunOn = inputsJson["states"].get<Vector<UnsignedInteger16>>();
	}

	if (inputsJson.contains("sort_buildings_file") && inputsJson["sort_buildings_file"].is_boolean()) {
	    sortBuildingsFile = inputsJson["sort_buildings_file"].get<Boolean>();
	}

	if (inputsJson.contains("generate_buildings") && inputsJson["generate_buildings"].is_boolean()) {
	    generateBuildings = inputsJson["generate_buildings"].get<Boolean>();
	}
	if (inputsJson.contains("generate_unitstacks") && inputsJson["generate_unitstacks"].is_boolean()) {
	    generateUnitstacks = inputsJson["generate_unitstacks"].get<Boolean>();
	}
	// Provinces to regenerate unit stacks for; empty means every province
	if (inputsJson.contains("unitstack_provinces") && inputsJson["unitstack_provinces"].is_array()) {
	    unitstackProvinces = inputsJson["unitstack_provinces"].get<Vector<UnsignedInteger16>>();
	}

	// Hand placed unitstacks.txt lines, written out exactly as given whenever unit stacks are generated
	if (inputsJson.contains("preset_unitstacks")) {
	    if (!inputsJson["preset_unitstacks"].is_array()) {
	        FatalError("'preset_unitstacks' in " + jsonPath + " must be a list of unitstacks.txt lines");
	    }

	    for (const auto& entry : inputsJson["preset_unitstacks"]) {
	        if (!entry.is_string()) {
	            FatalError("Every 'preset_unitstacks' entry in " + jsonPath + " must be a string, got " + entry.dump());
	        }
	        presetUnitstackLines.push_back(entry.get<String>());
	    }
	}

	// Hand placed buildings.txt lines, written out exactly as given on every run
	if (inputsJson.contains("preset_buildings")) {
	    if (!inputsJson["preset_buildings"].is_array()) {
	        FatalError("'preset_buildings' in " + jsonPath + " must be a list of buildings.txt lines");
	    }

	    for (const auto& entry : inputsJson["preset_buildings"]) {
	        if (!entry.is_string()) {
	            FatalError("Every 'preset_buildings' entry in " + jsonPath + " must be a string, got " + entry.dump());
	        }
	        presetLines.push_back(entry.get<String>());
	    }
	}
}

Set<String> LoadReplacePathsFromModFile(const Path& modDirectory) {
    UnsignedInteger32 modFileCount = 0;
    Path modFilePath;

    for (const auto& entry : std::filesystem::directory_iterator(modDirectory)) {
        if (entry.is_regular_file() && entry.path().extension() == ".mod") {
            ++modFileCount;
            modFilePath = entry.path();
        }
    }

    if (modFileCount == 0) {
        FatalError("No .mod files found in " + modDirectory.string());
    }
    else if (modFileCount > 1) {
        FatalError("More than one .mod files found in " + modDirectory.string());
    }

    Set<String> modReplaceDirectories;
    PdxJson modFile = ParseFileToPdxJson(modFilePath.string());

    if (!modFile.contains("replace_path") || !modFile["replace_path"].isList()) { return modReplaceDirectories; }

    for (const auto& replace_path : modFile.at("replace_path").asList()) {
        if (!replace_path.isString()) { continue; }

        modReplaceDirectories.insert(RemoveQuotes(replace_path.as<String>()));
    }

    return modReplaceDirectories;
}

struct SpawnPoint {
public:
    SignedInteger32 count;
    Boolean provincial;
    Boolean onlyCoastal;
    String name;

    SpawnPoint() : count(0), provincial(false), onlyCoastal(false), name() {}
    SpawnPoint(const SignedInteger32 count, const Boolean provincial, const Boolean onlyCoastal, const String& name)
        : count(count), provincial(provincial), onlyCoastal(onlyCoastal), name(name) {}
};

void LoadBuildings(
    const Vector<Path>& buildingFiles,
    Vector<SpawnPoint>& spawnPointsVector,
    Set<String>& autoGenerationDisabledSet
) {
    // Used to validate 'spawn_point = ' args in buildings
    Set<String> spawnPointNamesSet;

    for (const auto& filePath : buildingFiles) {
        PdxJson buildingFile = ParseFileToPdxJson(filePath.string());

        // Spawn points come first
        if (buildingFile.contains("spawn_points")) {
            for (const auto& spawnPointsDict: buildingFile.at("spawn_points").asList()) {
                for (const auto& [spawnPointName, spawnPointData] : spawnPointsDict.asDict()) {
                    String name = std::get<String>(spawnPointName);

                    const PdxJson& data = spawnPointData[0];
                    SignedInteger32 count = 1;
                    Boolean provincial = false;
                    Boolean onlyCoastal = false;

                    if (data.contains("disable_auto_nudging") && data["disable_auto_nudging"][0].isBool() && data["disable_auto_nudging"][0].as<Boolean>()) {
                        autoGenerationDisabledSet.insert(name);
                        spawnPointNamesSet.insert(name);
                        continue;
                    }

                    if (!data.contains("max") || !data["max"][0].isInt()) {
                        std::cout << std::format("Spawn point {0} doesn't contain a 'max' value, skipping entry\n", name);
                        continue;
                    }
                    count = data["max"][0].as<SignedInteger32>();

                    if (!data.contains("type") || !data["type"][0].isString()) {
                        std::cout << std::format("Spawn point {0} doesn't contain a 'type' value, skipping entry\n", name);
                        continue;
                    }
                    String type = data["type"][0].as<String>();
                    if (type == "province") {
                        provincial = true;
                    }
                    else if (type != "state") {
                        std::cout << std::format("Spawn point {0}'s 'type' value must be either 'state' or 'province' got {1}, skipping entry\n", name, type);
                        continue;
                    }

                    if (data.contains("only_costal") && data["only_costal"][0].isBool()) {
                        onlyCoastal = data["only_costal"][0].as<Boolean>();
                    }

                    spawnPointsVector.emplace_back(count, provincial, onlyCoastal, name);
                    spawnPointNamesSet.insert(name);
                }
            }
        }

        // Now look at buildings
        if (buildingFile.contains("buildings")) {
            for (const auto& buildingsDict: buildingFile.at("buildings").asList()) {
                for (const auto& [buildingName, buildingData] : buildingsDict.asDict()) {
                    String name = std::get<String>(buildingName);

                    const PdxJson& data = buildingData[0];

                    // If this building uses a spawn point ignore it
                    if (data.contains("spawn_point") && data["spawn_point"][0].isString() && spawnPointNamesSet.contains(data["spawn_point"][0].as<String>())) {
                        continue;
                    }

                    SignedInteger32 count = 1;
                    Boolean provincial = false;
                    Boolean onlyCoastal = false;

                    // If show_on_map does not exist just ignore it
                    if (!data.contains("show_on_map") || !data["show_on_map"][0].isInt()) {
                        continue;
                    }
                    count = data["show_on_map"][0].as<SignedInteger32>();

                    if (data.contains("only_costal") && data["only_costal"][0].isBool()) {
                        onlyCoastal = data["only_costal"][0].as<Boolean>();
                    }

                    if (data.contains("level_cap") && data.at("level_cap")[0].isDict() &&
                        data["level_cap"][0].contains("province_max") && data["level_cap"][0]["province_max"][0].isInt() &&
                        data["level_cap"][0]["province_max"][0].as<SignedInteger64>() > 0) {
                        provincial = true;
                    }

                    spawnPointsVector.emplace_back(count, provincial, onlyCoastal, name);
                    spawnPointNamesSet.insert(name);
                }
            }
        }
    }
}

enum TypeEnum : UnsignedInteger8 { Land, Lake, Sea };

struct Province {
    ColourRGB colour;
    TypeEnum type;

    // Worked out by looking at TypeEnum / provinces.bmp -> not definition.csv
    Boolean isCoastal = false;
    Set<UnsignedInteger16> coastalNeighbours{};

    // Pixel indexes belonging to this province
    Vector<UnsignedInteger32> pixelIndexes{};

    // Find the interior pixel of the province instead of just the width/height
    UnsignedInteger32 interiorPixel = 0;
    UnsignedInteger16 interiorPixelDepth = 0;

    UnsignedInteger16 stateId = 0;

    Province() : colour(), type(Land) { pixelIndexes.reserve(512); }
    Province(const ColourRGB colour, const TypeEnum type) : colour(colour), type(type) { pixelIndexes.reserve(512); }
};

struct State {
    UnsignedInteger16 id;
    Boolean isCoastal = false;
    Vector<UnsignedInteger16> provinces;

    State() : id(0), provinces() {}
    State(const UnsignedInteger16 id, const Vector<UnsignedInteger16>& provinces) : id(id), provinces(provinces) {}
};

Vector<Province> LoadProvinces(const Path& definitionsCsvPath, const HashMap<String, TypeEnum>& typeMap) {
	String provinceDefinitions = RemoveStringWhitespace(LoadFileToString(definitionsCsvPath.string()));

	// Initialise vector and reserve space
	Vector<Province> provincesVector;
	UnsignedInteger64 newLinesCount = 1;
    for (const auto& c : provinceDefinitions) if (c == ' ') { ++newLinesCount; }
    provincesVector.reserve(newLinesCount + 1);

	// There shouldn't be any line greater than 256 characters - use the stack instead of heap for optimisation purposes
	Char csvEntryArray[256]{};
    UnsignedInteger8 currentStringLength = 0;
    String entry = "";

	UnsignedInteger16 column = 0;
    UnsignedInteger32 currentLine = 0;

	//Store the current province's data in these
	ColourRGB colour;
	TypeEnum type = Land;

	// Go char-by-char
	for (const auto& c : provinceDefinitions) {
		//New line
        switch (c) {
			case ' ':
				if (column == 7) {
					csvEntryArray[currentStringLength++] = 0;
					entry = String(csvEntryArray);
				}
				else if (column < 7) { FatalError("Column count in definition.csv at line " + std::to_string(currentLine) + " is too short"); }

				provincesVector.emplace_back(colour, type);

				currentLine++; column = 0; currentStringLength = 0;

				break;

			case ';':
				csvEntryArray[currentStringLength++] = 0;
				entry = String(csvEntryArray);

				switch (column) {
					// Red
					case 1:
						if (!StringCanBecomeInteger(entry)) { FatalError("Bad colour definition in definition.csv at line " + std::to_string(currentLine)); }
						colour.r = std::stoi(entry);
						break;

					// Green
					case 2:
						if (!StringCanBecomeInteger(entry)) { FatalError("Bad colour definition in definition.csv at line " + std::to_string(currentLine)); }
						colour.g = std::stoi(entry);
						break;

					// Blue
					case 3:
						if (!StringCanBecomeInteger(entry)) { FatalError("Bad colour definition in definition.csv at line " + std::to_string(currentLine)); }
						colour.b = std::stoi(entry);
						break;

                    // Type
					case 4:
						if (!typeMap.contains(entry)) { FatalError("Bad province type definition in definition.csv at line " + std::to_string(currentLine)); }
						type = typeMap.at(entry);
						break;
				}

				column++;
				currentStringLength = 0;

				break;

			default:
				if (currentStringLength > 254) { FatalError("Entry too long in definition.csv at line " + std::to_string(currentLine)); }
				csvEntryArray[currentStringLength++] = c;
		}

	}

	if (column == 7) {
		csvEntryArray[currentStringLength++] = 0;
		entry = String(csvEntryArray);
	}
	else if (column < 7) { FatalError("Column count in definition.csv at line " + std::to_string(currentLine) + " is too short"); }

	provincesVector.emplace_back(colour, type);

	currentLine++; column = 0; currentStringLength = 0;

	return provincesVector;
}

struct PixelMap {
    UnsignedInteger32 width, height, area;
    Vector<UnsignedInteger8> heightmap;
    Vector<UnsignedInteger16> provinceIdMap;

    // How far each pixel is from the nearest pixel of a different province. One means
    // the pixel is on the border. FindProvinceInteriors fills this in; placement needs
    // it to keep models off province edges, which is why it is kept rather than
    // discarded once the interior points have been found.
    Vector<UnsignedInteger16> borderDistance;

    PixelMap(
        const Path& provincesBmpPath,
        const Path& heightmapBmpPath,
        Vector<Province>& provincesVector,
        const HashMap<UnsignedInteger32, UnsignedInteger16>& provinceColourToIndexMap
    ) {
        UnsignedInteger32 provincesBmpWidth = 0;
        UnsignedInteger32 provincesBmpHeight = 0;
        UnsignedInteger32 provincesBmpChannels = 0;
        UnsignedInteger64 provincesBmpDataOffset = 0;
		
		// Load provinces.bmp to a UnsignedInteger8*
		std::ifstream provincesBmpFile(provincesBmpPath.string(), std::ios::binary | std::ios::ate);
		if (!provincesBmpFile) {
			FatalError("Cannot open file " + provincesBmpPath.string());
		}
		SizeT provincesBmpFileSize = provincesBmpFile.tellg();
		provincesBmpFile.seekg(0, std::ios::beg);
		Char* provincesBmpRawData = new Char[provincesBmpFileSize];
		provincesBmpFile.read(provincesBmpRawData, provincesBmpFileSize);
		
		provincesBmpWidth = provincesBmpRawData[21] << 24 | provincesBmpRawData[20] << 16 | provincesBmpRawData[19] << 8 | provincesBmpRawData[18];
		provincesBmpHeight = provincesBmpRawData[25] << 24 | provincesBmpRawData[24] << 16 | provincesBmpRawData[23] << 8 | provincesBmpRawData[22];
		provincesBmpChannels = provincesBmpRawData[29] << 8 | provincesBmpRawData[28];
		provincesBmpDataOffset = provincesBmpRawData[11] << 8 | provincesBmpRawData[10];
		
		if (provincesBmpChannels != 24) {
			delete[] provincesBmpRawData;
            FatalError("provinces.bmp should have 24 bpp, instead has " + std::to_string(provincesBmpChannels));
        }
		
		// Set the map width/height/area
		width = provincesBmpWidth;
        height = provincesBmpHeight;
        area = width * height;
		
		// Assign province IDs based on the map
        UnsignedInteger32 rgbColour = 0;
        provinceIdMap = Vector<UnsignedInteger16>(area, 0);
		for (SizeT yInv = 0; yInv < height; yInv++) {
			SizeT realY = height - 1 - yInv;
			SizeT rowStart = realY * width;
			
			for (SizeT x = 0; x < width; x++) {
				SizeT index = rowStart + x;
				
				// Stored as BGR
				rgbColour =
					(static_cast<UnsignedInteger8>(provincesBmpRawData[provincesBmpDataOffset + 2]) << 16) |
					(static_cast<UnsignedInteger8>(provincesBmpRawData[provincesBmpDataOffset + 1]) << 8) |
					(static_cast<UnsignedInteger8>(provincesBmpRawData[provincesBmpDataOffset + 0]));

				if (!provinceColourToIndexMap.contains(rgbColour)) {
					FatalError(std::format(
						"No province has the colour {0}, {1}, {2} in provinces.bmp ({3}, {4})", 
						(UnsignedInteger32)provincesBmpRawData[provincesBmpDataOffset + 2], 
						(UnsignedInteger32)provincesBmpRawData[provincesBmpDataOffset + 1], 
						(UnsignedInteger32)provincesBmpRawData[provincesBmpDataOffset + 0], 
						index % width, 
						index / width
					));
				}

				// Set both the province ID map and the province's pixel vector
				UnsignedInteger16 provinceId = provinceColourToIndexMap.at(rgbColour);
				provinceIdMap[index] = provinceId;
				provincesVector[provinceId].pixelIndexes.push_back(index);

				provincesBmpDataOffset += 3;
			}
        }
		
		delete[] provincesBmpRawData;


		// Repeat for heightmap.bmp
		
		UnsignedInteger32 heightmapBmpWidth = 0;
        UnsignedInteger32 heightmapBmpHeight = 0;
        UnsignedInteger32 heightmapBmpChannels = 0;
        UnsignedInteger64 heightmapBmpDataOffset = 0;
		
		// Load heightmap.bmp to a UnsignedInteger8*
		std::ifstream heightmapBmpFile(heightmapBmpPath.string(), std::ios::binary | std::ios::ate);
		if (!heightmapBmpFile) {
			FatalError("Cannot open file " + heightmapBmpPath.string());
		}
		SizeT heightmapBmpFileSize = heightmapBmpFile.tellg();
		heightmapBmpFile.seekg(0, std::ios::beg);
		Char* heightmapBmpRawData = new Char[heightmapBmpFileSize];
		heightmapBmpFile.read(heightmapBmpRawData, heightmapBmpFileSize);
		
		heightmapBmpWidth = heightmapBmpRawData[21] << 24 | heightmapBmpRawData[20] << 16 | heightmapBmpRawData[19] << 8 | heightmapBmpRawData[18];
		heightmapBmpHeight = heightmapBmpRawData[25] << 24 | heightmapBmpRawData[24] << 16 | heightmapBmpRawData[23] << 8 | heightmapBmpRawData[22];
		heightmapBmpChannels = heightmapBmpRawData[29] << 8 | heightmapBmpRawData[28];
		heightmapBmpDataOffset = heightmapBmpRawData[11] << 8 | heightmapBmpRawData[10];
		
		if (heightmapBmpChannels != 8) {
			delete[] heightmapBmpRawData;
            FatalError("heightmap.bmp should have 8 bpp, instead has " + std::to_string(provincesBmpChannels));
        }
		
		// Verify w/h are the same
		if (heightmapBmpWidth != width || heightmapBmpHeight != height) {
			delete[] heightmapBmpRawData;
            FatalError("heightmap.bmp does not have the same dimensions as provinces.bmp");
        }
		
		// Assign heightmap values
		heightmap = Vector<UnsignedInteger8> (area);
		for (SizeT y = 0; y < height; y++) {
			SizeT srcRow = height - 1 - y; 
			UnsignedInteger8* srcRowStart = reinterpret_cast<UnsignedInteger8*>(heightmapBmpRawData) + heightmapBmpDataOffset + srcRow * width;
			UnsignedInteger8* dstRowStart = heightmap.data() + y * width;
			std::copy(srcRowStart, srcRowStart + width, dstRowStart);
		}
		
		delete[] heightmapBmpRawData;

    }
};

Boolean CoastalPixelFound(TypeEnum typeOne, TypeEnum type2){
    if (typeOne == Sea && (type2 == Land || type2 == Lake)) {
        return true;
    }
    else if ((typeOne == Land || typeOne == Lake) && type2 == Sea) {
        return true;
    }

    return false;
}

// Given our x and y coordinates, get the neighbour indexes
Array<SignedInteger64, 4> GetNeighbourIndexes(const PixelMap& pixelMap, const SizeT x, const SizeT y, const SignedInteger64 index) {
    Array<SignedInteger64, 4> indexesToCompare = {
        index - 1,
        index + 1,
        index - pixelMap.width,
        index + pixelMap.width
    };

    if (x == 0) { indexesToCompare[0] = index + pixelMap.width - 1; }
    else if (x == pixelMap.width - 1) { indexesToCompare[1] = index - pixelMap.width + 1; }

    if (y == 0) { indexesToCompare[2] = -1; }
    else if (y == pixelMap.height - 1) { indexesToCompare[3] = -1; }

    return indexesToCompare;
};

void UpdateCoastalStatuses(Vector<Province>& provincesVector, const PixelMap& pixelMap) {
    SignedInteger64 index = 0;
    for (SizeT y = 0; y < pixelMap.height; y++) {
        for (SizeT x = 0; x < pixelMap.width; x++) {
            const UnsignedInteger16 thisProvince = pixelMap.provinceIdMap[index];

            // Check left/right/up/down for a province with a different type
            Array<SignedInteger64, 4> indexesToCompare = GetNeighbourIndexes(pixelMap, x, y, index);

            // Compare this pixel's type to it's neighbour's types
            const TypeEnum thisProvinceType = provincesVector[thisProvince].type;

            for (const auto& indexToCompare : indexesToCompare) {
                if (indexToCompare == -1) { continue; }
                const UnsignedInteger16 neighbourProvince = pixelMap.provinceIdMap[indexToCompare];

                if (CoastalPixelFound(thisProvinceType, provincesVector[neighbourProvince].type)) {
                    provincesVector[thisProvince].isCoastal = true;
                    provincesVector[thisProvince].coastalNeighbours.insert(neighbourProvince);

                    provincesVector[neighbourProvince].isCoastal = true;
                    provincesVector[neighbourProvince].coastalNeighbours.insert(thisProvince);
                }
            }

            index++;
        }
    }
}

// Placement scoring. A candidate pixel is judged on how far it is from everything
// already placed, capped because past a dozen pixels the models already read as
// separate and chasing more just drives them into the corners.
constexpr SignedInteger32 placementSpreadCap = 12;

// How much room to insist on between a model and the province border, when the
// province is big enough to offer it. Raise it and models hug the middle; lower it
// and they drift towards the edges
constexpr SignedInteger32 placementClearanceTarget = 3;

// A province larger than this is sampled by stride rather than pixel by pixel, which
// keeps the cost flat on continent sized provinces without biasing where models land
constexpr SizeT placementCandidateCap = 1024;

void FindProvinceInteriors(Vector<Province>& provincesVector, PixelMap& pixelMap) {
    // Each pixels' distance to a nearest province
    Vector<UnsignedInteger16>& distances = pixelMap.borderDistance;
    distances.assign(pixelMap.area, 0);

    // Every pixel enters this exactly once, so works as both the queue and the visit order
    Vector<UnsignedInteger32> frontier;
    frontier.reserve(pixelMap.area);

    {
        SignedInteger64 index = 0;
        for (SizeT y = 0; y < pixelMap.height; y++) {
            for (SizeT x = 0; x < pixelMap.width; x++) {
                const UnsignedInteger16 thisProvince = pixelMap.provinceIdMap[index];
                Array<SignedInteger64, 4> indexesToCompare = GetNeighbourIndexes(pixelMap, x, y, index);

                for (const auto& indexToCompare : indexesToCompare) {
                    if (indexToCompare == -1 || pixelMap.provinceIdMap[indexToCompare] != thisProvince) {
                        distances[index] = 1;
                        frontier.push_back(static_cast<UnsignedInteger32>(index));
                        break;
                    }
                }

                index++;
            }
        }
    }

    {
        for (SizeT head = 0; head < frontier.size(); head++) {
            const SignedInteger64 index = static_cast<SignedInteger64>(frontier[head]);
            const UnsignedInteger16 thisProvince = pixelMap.provinceIdMap[index];

            const SizeT x = static_cast<SizeT>(index) % pixelMap.width;
            const SizeT y = static_cast<SizeT>(index) / pixelMap.width;

            Array<SignedInteger64, 4> indexesToCompare = GetNeighbourIndexes(pixelMap, x, y, index);

            for (const auto& indexToCompare : indexesToCompare) {
                if (indexToCompare == -1) { continue; }
                if (distances[indexToCompare] != 0) { continue; }                           // already reached
                if (pixelMap.provinceIdMap[indexToCompare] != thisProvince) { continue; }   // never leave the province

                distances[indexToCompare] = static_cast<UnsignedInteger16>(distances[index] + 1);
                frontier.push_back(static_cast<UnsignedInteger32>(indexToCompare));
            }
        }
    }

    for (auto& province : provincesVector) {
        province.interiorPixel = 0;
        province.interiorPixelDepth = 0;

        for (const auto& pixelIndex : province.pixelIndexes) {
            if (distances[pixelIndex] > province.interiorPixelDepth) {
                province.interiorPixelDepth = distances[pixelIndex];
                province.interiorPixel = pixelIndex;
            }
        }
    }
}

// Chebyshev distance between two pixels, taking the shorter way round the seam
SignedInteger32 PixelDistance(const PixelMap& pixelMap, const UnsignedInteger32 a, const UnsignedInteger32 b) {
    const SignedInteger32 ax = static_cast<SignedInteger32>(a % pixelMap.width);
    const SignedInteger32 ay = static_cast<SignedInteger32>(a / pixelMap.width);
    const SignedInteger32 bx = static_cast<SignedInteger32>(b % pixelMap.width);
    const SignedInteger32 by = static_cast<SignedInteger32>(b / pixelMap.width);

    SignedInteger32 dx = std::abs(ax - bx);
    if (dx > static_cast<SignedInteger32>(pixelMap.width) / 2) { dx = static_cast<SignedInteger32>(pixelMap.width) - dx; }

    return std::max(dx, std::abs(ay - by));
}

// Holds the candidate pixels of every province in one state, together with how far
// each of them currently sits from the nearest model already placed anywhere in the
// state. Keeping that distance and updating it as models land turns the search from
// "every candidate against every placed model" into one pass per placement, which is
// what makes this affordable on a map with fourteen thousand provinces.
//
// It replaces sampling a box around each province's interior point. A box big enough
// to hold every model overflows a small province, so the models that fell outside it
// used to be dropped onto whatever pixel came next in the province's raster ordered
// pixel list. That packed them into horizontal runs along whichever row the scan
// happened to start on, which in a province ten pixels across meant its border.
struct StatePlacements {
    struct Candidates {
        UnsignedInteger16 provinceIndex = 0;
        Boolean coastal = false;
        SignedInteger32 clearanceTarget = 1;
        Vector<UnsignedInteger32> pixels;
        Vector<SignedInteger32> spread;   // distance to the nearest model already placed
    };

    Vector<Candidates> provinces;
    Vector<UnsignedInteger32> taken;

    void Build(const PixelMap& pixelMap, const Vector<Province>& provincesVector, const Vector<UnsignedInteger16>& stateProvinces) {
        (void)pixelMap;
        provinces.clear();
        taken.clear();

        for (const auto& provinceIndex : stateProvinces) {
            if (provinceIndex >= provincesVector.size()) { continue; }

            const Province& province = provincesVector[provinceIndex];
            if (province.type != Land || province.pixelIndexes.empty()) { continue; }

            Candidates c;
            c.provinceIndex = provinceIndex;
            c.coastal = province.isCoastal;
            c.clearanceTarget = std::max(1, std::min<SignedInteger32>(
                placementClearanceTarget, static_cast<SignedInteger32>(province.interiorPixelDepth)));

            // Every pixel of a small province is a candidate. A large one is sampled by
            // stride, which caps the cost without biasing towards any part of it
            const SizeT size = province.pixelIndexes.size();
            const SizeT step = (size + placementCandidateCap - 1) / placementCandidateCap;
            c.pixels.reserve((size + step - 1) / step);
            for (SizeT i = 0; i < size; i += step) { c.pixels.push_back(province.pixelIndexes[i]); }
            c.spread.assign(c.pixels.size(), placementSpreadCap);

            provinces.push_back(std::move(c));
        }
    }

    void Add(const PixelMap& pixelMap, const UnsignedInteger32 pixel) {
        taken.push_back(pixel);
        for (auto& c : provinces) {
            for (SizeT i = 0; i < c.pixels.size(); i++) {
                c.spread[i] = std::min(c.spread[i], PixelDistance(pixelMap, c.pixels[i], pixel));
            }
        }
    }

    // Takes the best free spot in the state, or in just its coastal provinces. Clearance
    // is a filter rather than part of a score, because scoring it loses: pushing a model
    // as far as it can get from its neighbours pushes it into a corner, and a few points
    // of clearance never outweigh that.
    // onlyProvince restricts the search to one province, which is what a province
    // scoped type needs; anyProvince lets a state scoped type use the whole state.
    static constexpr UnsignedInteger16 anyProvince = 0xFFFF;

    Boolean Take(const PixelMap& pixelMap, const Boolean coastalOnly, const UnsignedInteger16 onlyProvince, UnsignedInteger32& chosen) {
        for (SignedInteger32 relax = 0; relax < placementClearanceTarget; relax++) {
            Boolean found = false;
            SignedInteger32 bestSpread = 0;
            UnsignedInteger32 bestPixel = 0;

            for (const auto& c : provinces) {
                if (coastalOnly && !c.coastal) { continue; }
                if (onlyProvince != anyProvince && c.provinceIndex != onlyProvince) { continue; }

                const SignedInteger32 minDepth = std::max(1, c.clearanceTarget - relax);

                for (SizeT i = 0; i < c.pixels.size(); i++) {
                    if (c.spread[i] <= 0) { continue; }   // already occupied
                    if (static_cast<SignedInteger32>(pixelMap.borderDistance[c.pixels[i]]) < minDepth) { continue; }

                    // Ties go to the lower pixel index, so two runs over one map agree
                    if (!found || c.spread[i] > bestSpread) { found = true; bestSpread = c.spread[i]; bestPixel = c.pixels[i]; }
                }
            }

            if (found) { chosen = bestPixel; Add(pixelMap, bestPixel); return true; }
        }

        return false;
    }
};

void LoadStateFiles(const Vector<Path>& stateFiles, Vector<Province>& provincesVector, Vector<State>& statesVector) {
    statesVector.reserve(stateFiles.size());

    for (const auto& stateFile : stateFiles) {
        PdxJson stateFileData = ParseFileToPdxJson(stateFile.string());

        if (!stateFileData.contains("state")) { continue; }

        for (const auto& stateData : stateFileData["state"].asList()) {
            if (!stateData.contains("id") || !stateData["id"][0].isInt()) {
                FatalError("State in " + stateFile.string() + " does not have a valid ID");
            }
            if (!stateData.contains("provinces") || !stateData["provinces"][0].isList() || !stateData["provinces"][0][0].isInt()) {
                FatalError("State in " + stateFile.string() + " does not have a valid provinces list");
            }

            statesVector.emplace_back(
                stateData["id"][0].as<UnsignedInteger16>(),
                stateData["provinces"][0].asVector<UnsignedInteger16>()
            );
        }
    }

    std::sort(statesVector.begin(), statesVector.end(), [](const State& a, const State& b) { return a.id < b.id; });

    for (auto& state : statesVector) {
        for (const auto& provinceId : state.provinces) {
            provincesVector[provinceId].stateId = state.id;

            if (provincesVector[provinceId].isCoastal) {
                state.isCoastal = true;
            }
        }
    }
}

Vector<String> LoadBuildingsToKeep(
    const Path& buildingsFile,
    const Set<UnsignedInteger16>& statesToRunOnSet,
    const Set<String>& autoGenerationDisabledSet
) {
    std::ifstream file(buildingsFile.string());

    const Boolean runOnEveryState = statesToRunOnSet.empty();

    String line;
    UnsignedInteger32 lineNumber = 0;
    Vector<String> keptLines;
    keptLines.reserve(96000);

    while (std::getline(file, line)) {
        lineNumber++;

        // Handle windows/mac differences and empty/comment lines
        if (!line.empty() && line.back() == '\r') { line.pop_back(); }
        const String trimmedLine = RemoveStringWhitespace(line);
        if (trimmedLine.empty() || trimmedLine[0] == '#') { continue; }

        // Only the first two fields decide anything of value for us, only look at themp
        const SizeT firstSemicolon = line.find(';');
        const SizeT secondSemicolon = (firstSemicolon == String::npos) ? String::npos : line.find(';', firstSemicolon + 1);

        if (secondSemicolon == String::npos) {
            FatalError(std::format("{0} line {1} does not have a state and a building type", buildingsFile.string(), lineNumber));
        }

        const String stateStr = RemoveStringWhitespace(line.substr(0, firstSemicolon));
        const String building  = RemoveStringWhitespace(line.substr(firstSemicolon + 1, secondSemicolon - firstSemicolon - 1));

        if (building.empty()) {
            FatalError(std::format("{0} line {1} has no building type", buildingsFile.string(), lineNumber));
        }
        if (!StringCanBecomeInteger(stateStr) || stateStr.size() > 5 || stateStr[0] == '-' || stateStr[0] == '+') {
            FatalError(std::format("{0} line {1} does not start with a state id, got \"{2}\"", buildingsFile.string(), lineNumber, stateStr));
        }

        const UnsignedInteger16 stateId = std::stoi(stateStr);

        const Boolean keepForState = !runOnEveryState && !statesToRunOnSet.contains(stateId);

        if (keepForState || autoGenerationDisabledSet.contains(building)) {
            keptLines.push_back(line);
        }
    }

    return keptLines;
}


constexpr Float64 seaLevelHeight = 9.50;
const String floatingHarbourName = "floating_harbor";
constexpr SignedInteger32 portFacingRadius = 8;
constexpr SignedInteger32 floatingHarbourOffshoreDistance = 7;
constexpr Float64 quarterTurn = 1.57079632679;

// Only these two types name the sea they open onto. Verified against the existing
// map/buildings.txt: all 2508 naval_base_spawn and all 2349 floating_harbor lines
// carry a non zero last column, and every other type carries zero. A port with no
// sea province crashes the game while it loads the map.
Boolean TypeNeedsSeaProvince(const String& name) {
    return name == "naval_base_spawn" || name == "floating_harbor";
}

// The sea a province's ports open onto: the lowest numbered sea province it
// touches, so the choice is identical on every run. Zero when there is none.
UnsignedInteger16 GetPortSeaProvince(const Vector<Province>& provincesVector, const Province& province) {
    UnsignedInteger16 seaProvince = 0;

    for (const auto& neighbour : province.coastalNeighbours) {
        if (provincesVector[neighbour].type != Sea) { continue; }
        if (seaProvince == 0 || neighbour < seaProvince) { seaProvince = neighbour; }
    }

    return seaProvince;
}

struct PortSite {
    UnsignedInteger32 landPixel = 0;
    UnsignedInteger32 seaPixel = 0;
    Boolean found = false;
};

// Where on the shoreline a port should stand. Preferring the spot with the most
// open water in front of it keeps ports out of one pixel inlets, where the model
// clips through the land behind it.
PortSite FindPortSite(const PixelMap& pixelMap, const Province& province, const UnsignedInteger16 seaProvince) {
    PortSite site;
    UnsignedInteger32 bestOpenness = 0;

    for (const auto& pixel : province.pixelIndexes) {
        const SizeT x = pixel % pixelMap.width;
        const SizeT y = pixel / pixelMap.width;

        const Array<SignedInteger64, 4> indexesToCompare = GetNeighbourIndexes(pixelMap, x, y, static_cast<SignedInteger64>(pixel));

        for (const auto& indexToCompare : indexesToCompare) {
            if (indexToCompare == -1) { continue; }
            if (pixelMap.provinceIdMap[indexToCompare] != seaProvince) { continue; }

            const SignedInteger32 seaX = static_cast<SignedInteger32>(indexToCompare % pixelMap.width);
            const SignedInteger32 seaY = static_cast<SignedInteger32>(indexToCompare / pixelMap.width);

            UnsignedInteger32 openness = 0;
            for (SignedInteger32 dy = -4; dy <= 4; dy++) {
                const SignedInteger32 sampleY = seaY + dy;
                if (sampleY < 0 || sampleY >= pixelMap.height) { continue; }

                for (SignedInteger32 dx = -4; dx <= 4; dx++) {
                    // The map is a cylinder, so the sample window wraps sideways
                    SignedInteger32 sampleX = seaX + dx;
                    while (sampleX < 0) { sampleX += pixelMap.width; }
                    while (sampleX >= pixelMap.width) { sampleX -= pixelMap.width; }

                    const UnsignedInteger32 sample = static_cast<UnsignedInteger32>(sampleY) * pixelMap.width + static_cast<UnsignedInteger32>(sampleX);
                    if (pixelMap.provinceIdMap[sample] == seaProvince) { openness++; }
                }
            }

            if (!site.found || openness > bestOpenness) {
                site.found = true;
                bestOpenness = openness;
                site.landPixel = pixel;
                site.seaPixel = static_cast<UnsignedInteger32>(indexToCompare);
            }
        }
    }

    return site;
}

// Deterministic hash used everywhere a placement decision needs to look random but
// stay identical between runs, so two runs over an unchanged map produce the same
// file and a diff shows only what really moved.
UnsignedInteger64 PlacementHash(const UnsignedInteger64 a, const String& name, const UnsignedInteger64 b, const UnsignedInteger64 c) {
    UnsignedInteger64 hash = 0xCBF29CE484222325ULL;

    for (const auto& value : { a, b, c }) {
        hash = (hash ^ value) * 0x100000001B3ULL;
        hash ^= hash >> 29;
    }
    for (const auto& character : name) {
        hash = (hash ^ static_cast<UnsignedInteger8>(character)) * 0x100000001B3ULL;
    }

    hash ^= hash >> 33;
    return hash;
}

// A stable pseudo random facing, so models do not all point the same way while the
// file stays byte identical between runs. The name is folded in as well, or two
// different types sharing one pixel would sit at the same angle and read as a
// single object.
Float64 RotationForPixel(const UnsignedInteger32 pixel, const String& name) {
    return static_cast<Float64>(PlacementHash(pixel, name, 0, 0) % 6283) / 1000.0;
}

// The angle from a pixel towards the bulk of a province around it, found by
// averaging that province's pixels inside a window. Aiming at a single shore pixel
// instead would only ever give the four cardinal directions, because the step from
// land to sea is one 4-neighbour hop, so every harbour on a diagonal or curved coast
// would sit visibly askew to the land it serves.
Float64 RotationTowardsProvince(
    const PixelMap& pixelMap,
    const UnsignedInteger32 fromPixel,
    const UnsignedInteger16 provinceIndex,
    const SignedInteger32 radius,
    Boolean& found
) {
    found = false;

    const SignedInteger32 fromX = static_cast<SignedInteger32>(fromPixel % pixelMap.width);
    const SignedInteger32 fromY = static_cast<SignedInteger32>(fromPixel / pixelMap.width);

    Float64 sumX = 0.0;
    Float64 sumY = 0.0;
    UnsignedInteger32 samples = 0;

    for (SignedInteger32 dy = -radius; dy <= radius; dy++) {
        const SignedInteger32 y = fromY + dy;
        if (y < 0 || y >= pixelMap.height) { continue; }

        for (SignedInteger32 dx = -radius; dx <= radius; dx++) {
            // The map is a cylinder, so x wraps. dx itself is already the signed
            // offset, so nothing has to be unwrapped when it is accumulated
            SignedInteger32 x = fromX + dx;
            while (x < 0) { x += pixelMap.width; }
            while (x >= pixelMap.width) { x -= pixelMap.width; }

            const UnsignedInteger32 pixel = static_cast<UnsignedInteger32>(y) * pixelMap.width + static_cast<UnsignedInteger32>(x);
            if (pixelMap.provinceIdMap[pixel] != provinceIndex) { continue; }

            sumX += static_cast<Float64>(dx);
            sumY += static_cast<Float64>(dy);
            samples++;
        }
    }

    // Nothing of the province in range, so the caller has to fall back. Reporting it
    // rather than returning zero matters because zero is a real angle: due east
    if (samples == 0) { return 0.0; }
    found = true;

    // World z runs south to north while pixel rows run north to south
    return std::atan2(-sumY / static_cast<Float64>(samples), sumX / static_cast<Float64>(samples));
}

// The angle a model at fromPixel needs in order to point at toPixel. World z runs
// south to north while pixel rows run north to south, so the vertical delta is
// negated on the way into world space.
Float64 RotationFacing(const PixelMap& pixelMap, const UnsignedInteger32 fromPixel, const UnsignedInteger32 toPixel) {
    const Float64 fromX = static_cast<Float64>(fromPixel % pixelMap.width);
    const Float64 fromY = static_cast<Float64>(fromPixel / pixelMap.width);
    const Float64 toX   = static_cast<Float64>(toPixel % pixelMap.width);
    const Float64 toY   = static_cast<Float64>(toPixel / pixelMap.width);

    return std::atan2(fromY - toY, toX - fromX);
}

// Walks out from the shore into open water, staying inside the same sea province, so
// a floating harbour sits clear of the coastline instead of clipping it.
UnsignedInteger32 PushOffshore(
    const PixelMap& pixelMap,
    const UnsignedInteger32 landPixel,
    const UnsignedInteger32 seaPixel,
    const UnsignedInteger16 seaProvince,
    const SignedInteger32 distance
) {
    const SignedInteger32 landX = static_cast<SignedInteger32>(landPixel % pixelMap.width);
    const SignedInteger32 landY = static_cast<SignedInteger32>(landPixel / pixelMap.width);
    const SignedInteger32 seaX  = static_cast<SignedInteger32>(seaPixel % pixelMap.width);
    const SignedInteger32 seaY  = static_cast<SignedInteger32>(seaPixel / pixelMap.width);

    // The two are 4-neighbours, so each step is -1, 0 or 1. Anything larger means the
    // pair straddles the seam where the map wraps, and the direction is inverted
    SignedInteger32 stepX = seaX - landX;
    if (stepX > 1) { stepX = -1; }
    else if (stepX < -1) { stepX = 1; }

    const SignedInteger32 stepY = seaY - landY;

    UnsignedInteger32 offshore = seaPixel;

    for (SignedInteger32 step = 1; step <= distance; step++) {
        const SignedInteger32 y = seaY + stepY * step;
        if (y < 0 || y >= pixelMap.height) { break; }

        SignedInteger32 x = seaX + stepX * step;
        while (x < 0) { x += pixelMap.width; }
        while (x >= pixelMap.width) { x -= pixelMap.width; }

        const UnsignedInteger32 pixel = static_cast<UnsignedInteger32>(y) * pixelMap.width + static_cast<UnsignedInteger32>(x);
        if (pixelMap.provinceIdMap[pixel] != seaProvince) { break; }

        offshore = pixel;
    }

    return offshore;
}

// ----Coastal (non port) buildings----
// Types flagged only_costal that are not ports (coastal bunkers, dockyards, naval
// supply hubs, naval headquarters...) stand on the shoreline and face the sea the
// same way ports do. Unlike ports they must NOT name a sea province in the last
// column: only the port types carry one, every other type carries zero.

// A land pixel on the shore, together with the sea pixel it touches
struct ShoreCandidate {
    UnsignedInteger32 landPixel = 0;
    UnsignedInteger32 seaPixel = 0;
    UnsignedInteger16 seaProvince = 0;
    UnsignedInteger32 openness = 0;
};

// How much sea lies around a sea pixel. Used the same way as for ports: the more open
// water in front of a model, the less it clips through land in a narrow inlet
UnsignedInteger32 SeaOpenness(const PixelMap& pixelMap, const Vector<Province>& provincesVector, const UnsignedInteger32 seaPixel) {
    const SignedInteger32 seaX = static_cast<SignedInteger32>(seaPixel % pixelMap.width);
    const SignedInteger32 seaY = static_cast<SignedInteger32>(seaPixel / pixelMap.width);

    UnsignedInteger32 openness = 0;
    for (SignedInteger32 dy = -4; dy <= 4; dy++) {
        const SignedInteger32 sampleY = seaY + dy;
        if (sampleY < 0 || sampleY >= static_cast<SignedInteger32>(pixelMap.height)) { continue; }

        for (SignedInteger32 dx = -4; dx <= 4; dx++) {
            SignedInteger32 sampleX = seaX + dx;
            while (sampleX < 0) { sampleX += pixelMap.width; }
            while (sampleX >= static_cast<SignedInteger32>(pixelMap.width)) { sampleX -= pixelMap.width; }

            const UnsignedInteger32 sample = static_cast<UnsignedInteger32>(sampleY) * pixelMap.width + static_cast<UnsignedInteger32>(sampleX);
            if (provincesVector[pixelMap.provinceIdMap[sample]].type == Sea) { openness++; }
        }
    }

    return openness;
}

// Every shore pixel of a land province: those with a sea pixel as a 4-neighbour. Where
// a pixel touches more than one sea pixel, the most open one is kept
void AddShoreCandidates(
    const PixelMap& pixelMap,
    const Vector<Province>& provincesVector,
    const UnsignedInteger16 provinceIndex,
    Vector<ShoreCandidate>& candidates
) {
    const Province& province = provincesVector[provinceIndex];
    if (province.type != Land || !province.isCoastal) { return; }

    for (const auto& pixel : province.pixelIndexes) {
        const SizeT x = pixel % pixelMap.width;
        const SizeT y = pixel / pixelMap.width;

        Boolean found = false;
        ShoreCandidate best;

        for (const auto& neighbour : GetNeighbourIndexes(pixelMap, x, y, static_cast<SignedInteger64>(pixel))) {
            if (neighbour == -1) { continue; }

            const UnsignedInteger16 neighbourProvince = pixelMap.provinceIdMap[neighbour];
            if (provincesVector[neighbourProvince].type != Sea) { continue; }

            const UnsignedInteger32 openness = SeaOpenness(pixelMap, provincesVector, static_cast<UnsignedInteger32>(neighbour));
            if (!found || openness > best.openness) {
                found = true;
                best.landPixel = pixel;
                best.seaPixel = static_cast<UnsignedInteger32>(neighbour);
                best.seaProvince = neighbourProvince;
                best.openness = openness;
            }
        }

        if (found) { candidates.push_back(best); }
    }
}

// Minimum gaps (in pixels) to every model already placed in the state, tried in turn.
// Within a tier the most open stretch of coast wins. The final zero tier only exists
// so a province with a single shore pixel still gets its model.
constexpr Array<SignedInteger32, 4> coastalSpacingTiers = { 4, 2, 1, 0 };

// Picks the best free shore pixel out of candidates and marks it as taken in the state
Boolean TakeShoreCandidate(
    const PixelMap& pixelMap,
    const Vector<ShoreCandidate>& candidates,
    StatePlacements& placements,
    ShoreCandidate& chosen
) {
    if (candidates.empty()) { return false; }

    // Distance from each candidate to the nearest model already in the state
    Vector<SignedInteger32> spread(candidates.size(), placementSpreadCap);
    for (SizeT i = 0; i < candidates.size(); i++) {
        for (const auto& taken : placements.taken) {
            spread[i] = std::min(spread[i], PixelDistance(pixelMap, candidates[i].landPixel, taken));
        }
    }

    for (const auto& minimumSpread : coastalSpacingTiers) {
        Boolean found = false;
        SizeT best = 0;

        for (SizeT i = 0; i < candidates.size(); i++) {
            if (spread[i] < minimumSpread) { continue; }

            if (!found) { found = true; best = i; continue; }

            const ShoreCandidate& c = candidates[i];
            const ShoreCandidate& b = candidates[best];

            // Most open water first, then furthest from other models, then the lowest
            // pixel index so two runs over one map agree
            if (c.openness != b.openness) { if (c.openness > b.openness) { best = i; } continue; }
            if (spread[i] != spread[best]) { if (spread[i] > spread[best]) { best = i; } continue; }
            if (c.landPixel < b.landPixel) { best = i; }
        }

        if (found) {
            chosen = candidates[best];
            placements.Add(pixelMap, chosen.landPixel);
            return true;
        }
    }

    return false;
}

// Faces a shore model out to sea, exactly as ports are faced
Float64 RotationOutToSea(const PixelMap& pixelMap, const ShoreCandidate& site) {
    Boolean facingFound = false;
    Float64 rotation = RotationTowardsProvince(pixelMap, site.landPixel, site.seaProvince, portFacingRadius, facingFound);
    if (!facingFound) { rotation = RotationFacing(pixelMap, site.landPixel, site.seaPixel); }

    return rotation + quarterTurn;
}

// Scatters a state's models across the whole state, keeping each one clear of every
// other state level model already placed there. `taken` is shared by every state
// scoped type in the state, which is what stops two different buildings landing on
// one pixel; it is appended to as models are accepted.
Vector<UnsignedInteger32> PickStatePlacements(
    const PixelMap& pixelMap,
    StatePlacements& placements,
    const Boolean coastalOnly,
    const SizeT count,
    const UnsignedInteger16 onlyProvince = StatePlacements::anyProvince
) {
    Vector<UnsignedInteger32> pixels;
    pixels.reserve(count);

    for (SizeT modelIndex = 0; modelIndex < count; modelIndex++) {
        UnsignedInteger32 chosen = 0;
        if (!placements.Take(pixelMap, coastalOnly, onlyProvince, chosen)) { break; }
        pixels.push_back(chosen);
    }

    return pixels;
}


// Hands out up to count pixels of the province, walking outwards ring by ring from
// a centre, so repeated models of one type do not stack on a single pixel. Used for
// ports, which have to start from the shoreline rather than the middle.
Vector<UnsignedInteger32> SpreadInProvince(
    const PixelMap& pixelMap,
    const UnsignedInteger16 provinceIndex,
    const UnsignedInteger32 centrePixel,
    const SizeT count,
    const SignedInteger32 maxRadius,
    const Vector<UnsignedInteger32>& alreadyPlaced = {}
) {
    Vector<UnsignedInteger32> pixels;
    if (count == 0) { return pixels; }
    pixels.reserve(count);

    const SignedInteger32 centreX = static_cast<SignedInteger32>(centrePixel % pixelMap.width);
    const SignedInteger32 centreY = static_cast<SignedInteger32>(centrePixel / pixelMap.width);

    // Past half the map width the horizontal wrap brings the walk back around to
    // pixels it has already visited, so never let the radius reach that far
    const SignedInteger32 radiusLimit = std::min(maxRadius, static_cast<SignedInteger32>(pixelMap.width / 2));

    // Try to keep models a few pixels apart, but relax rather than fail in a
    // province too small to honour it
    for (SignedInteger32 spacing = 3; spacing >= 0; spacing--) {
        pixels.clear();

        for (SignedInteger32 radius = 0; radius <= radiusLimit && pixels.size() < count; radius++) {
            for (SignedInteger32 dy = -radius; dy <= radius && pixels.size() < count; dy++) {
                for (SignedInteger32 dx = -radius; dx <= radius && pixels.size() < count; dx++) {
                    // Only the outermost ring is new on each pass
                    if (radius > 0 && std::abs(dx) != radius && std::abs(dy) != radius) { continue; }

                    const SignedInteger32 y = centreY + dy;
                    if (y < 0 || y >= pixelMap.height) { continue; }

                    SignedInteger32 x = centreX + dx;
                    while (x < 0) { x += pixelMap.width; }
                    while (x >= pixelMap.width) { x -= pixelMap.width; }

                    const UnsignedInteger32 pixel = static_cast<UnsignedInteger32>(y) * pixelMap.width + static_cast<UnsignedInteger32>(x);
                    if (pixelMap.provinceIdMap[pixel] != provinceIndex) { continue; }

                    Boolean tooClose = false;

                    // Models already standing nearby (presets) are kept clear of
                    // exactly like the ones chosen in this call
                    for (const auto& placed : alreadyPlaced) {
                        if (placed == pixel) { tooClose = true; break; }

                        const SignedInteger32 placedX = static_cast<SignedInteger32>(placed % pixelMap.width);
                        const SignedInteger32 placedY = static_cast<SignedInteger32>(placed / pixelMap.width);
                        if (std::abs(placedX - x) < spacing && std::abs(placedY - y) < spacing) { tooClose = true; break; }
                    }
                    if (tooClose) { continue; }

                    for (const auto& chosen : pixels) {
                        // One model per spot: the same pixel can be reachable at more
                        // than one offset once the walk wraps
                        if (chosen == pixel) { tooClose = true; break; }

                        const SignedInteger32 chosenX = static_cast<SignedInteger32>(chosen % pixelMap.width);
                        const SignedInteger32 chosenY = static_cast<SignedInteger32>(chosen / pixelMap.width);
                        if (std::abs(chosenX - x) < spacing && std::abs(chosenY - y) < spacing) { tooClose = true; break; }
                    }
                    if (tooClose) { continue; }

                    pixels.push_back(pixel);
                }
            }
        }

        if (pixels.size() >= count) { break; }
    }

    return pixels;
}

String FormatBuildingLine(
    const PixelMap& pixelMap,
    const UnsignedInteger16 stateId,
    const String& name,
    const UnsignedInteger32 pixel,
    const Float64 rotation,
    const UnsignedInteger16 seaProvince,
    const Boolean floats = false
) {
    const Float64 x = static_cast<Float64>(pixel % pixelMap.width);
    const Float64 pixelY = static_cast<Float64>(pixel / pixelMap.width);
    const Float64 y = floats ? seaLevelHeight : std::max(seaLevelHeight, static_cast<Float64>(pixelMap.heightmap[pixel]) / 10.0);
    const Float64 z = static_cast<Float64>(pixelMap.height - 1) - pixelY;

    Char lineBuffer[256];
    const int written = std::snprintf(lineBuffer, sizeof(lineBuffer), "%u;%s;%.2f;%.2f;%.2f;%.2f;%u",
        static_cast<unsigned>(stateId), name.c_str(), x, y, z, rotation, static_cast<unsigned>(seaProvince));

    if (written <= 0 || written >= static_cast<int>(sizeof(lineBuffer))) {
        FatalError("Building line too long to write for " + name);
    }

    return String(lineBuffer, static_cast<SizeT>(written));
}

// A building line from inputs.json's "preset_buildings", written to buildings.txt
// as-is. Each one also counts towards its type's quota in its state/province, so
// the generator does not add a second model of that type next to it.
struct PresetBuilding {
    String line;
    UnsignedInteger16 stateId = 0;
    String name;
    UnsignedInteger32 pixel = 0;
    UnsignedInteger16 provinceIndex = 0;   // the land province it belongs to
    Boolean onMap = false;                 // false: its position could not be matched to a land province
};

// How far from a model standing off the coast (a floating harbour, say) to look for
// the land province it belongs to
constexpr SignedInteger32 presetLandSearchRadius = 16;

Vector<PresetBuilding> ParsePresetBuildings(
    const Vector<String>& presetLines,
    const Vector<Province>& provincesVector,
    const PixelMap& pixelMap
) {
    Vector<PresetBuilding> presets;
    presets.reserve(presetLines.size());

    for (const auto& rawLine : presetLines) {
        PresetBuilding preset;
        preset.line = rawLine;
        while (!preset.line.empty() && (preset.line.back() == '\r' || preset.line.back() == '\n' || CharIsWhitespace(preset.line.back()))) { preset.line.pop_back(); }
        while (!preset.line.empty() && CharIsWhitespace(preset.line.front())) { preset.line.erase(preset.line.begin()); }

        Vector<String> fields;
        SizeT fieldStart = 0;
        while (true) {
            const SizeT semicolon = preset.line.find(';', fieldStart);
            fields.push_back(RemoveStringWhitespace(preset.line.substr(fieldStart, semicolon == String::npos ? String::npos : semicolon - fieldStart)));
            if (semicolon == String::npos) { break; }
            fieldStart = semicolon + 1;
        }

        if (fields.size() != 7) {
            FatalError(std::format("preset_buildings line \"{0}\" should have 7 ';' separated fields, has {1}", preset.line, fields.size()));
        }
        if (!StringCanBecomeInteger(fields[0]) || fields[0][0] == '-' || fields[0].size() > 5) {
            FatalError(std::format("preset_buildings line \"{0}\" does not start with a state id", preset.line));
        }
        if (fields[1].empty()) {
            FatalError(std::format("preset_buildings line \"{0}\" has no building type", preset.line));
        }
        for (SizeT i = 2; i < 6; i++) {
            if (!StringCanBecomeFloat(fields[i]) && !StringCanBecomeInteger(fields[i])) {
                FatalError(std::format("preset_buildings line \"{0}\" field {1} (\"{2}\") is not a number", preset.line, i + 1, fields[i]));
            }
        }
        if (!StringCanBecomeInteger(fields[6])) {
            FatalError(std::format("preset_buildings line \"{0}\" should end with a sea province id (0 for none)", preset.line));
        }

        preset.stateId = static_cast<UnsignedInteger16>(std::stoi(fields[0]));
        preset.name = fields[1];

        // World x is the pixel column and world z counts rows up from the bottom
        const SignedInteger64 pixelX = std::llround(std::stod(fields[2]));
        const SignedInteger64 pixelY = static_cast<SignedInteger64>(pixelMap.height) - 1 - std::llround(std::stod(fields[4]));

        if (pixelX < 0 || pixelX >= pixelMap.width || pixelY < 0 || pixelY >= pixelMap.height) {
            std::cout << std::format("preset_buildings line \"{0}\" is off the map; it is still written, but the generator will not know where it is\n", preset.line);
            presets.push_back(preset);
            continue;
        }

        preset.pixel = static_cast<UnsignedInteger32>(pixelY) * pixelMap.width + static_cast<UnsignedInteger32>(pixelX);

        // On land: that province. Off the coast: the nearest land pixel in its own state
        const UnsignedInteger16 directProvince = pixelMap.provinceIdMap[preset.pixel];
        if (provincesVector[directProvince].type == Land) {
            preset.provinceIndex = directProvince;
            preset.onMap = true;
        }
        else {
            SignedInteger32 bestDistance = presetLandSearchRadius + 1;

            for (SignedInteger32 dy = -presetLandSearchRadius; dy <= presetLandSearchRadius; dy++) {
                const SignedInteger64 y = pixelY + dy;
                if (y < 0 || y >= pixelMap.height) { continue; }

                for (SignedInteger32 dx = -presetLandSearchRadius; dx <= presetLandSearchRadius; dx++) {
                    const SignedInteger32 distance = std::max(std::abs(dx), std::abs(dy));
                    if (distance >= bestDistance) { continue; }

                    SignedInteger64 x = pixelX + dx;
                    while (x < 0) { x += pixelMap.width; }
                    while (x >= pixelMap.width) { x -= pixelMap.width; }

                    const UnsignedInteger16 province = pixelMap.provinceIdMap[static_cast<SizeT>(y) * pixelMap.width + static_cast<SizeT>(x)];
                    if (provincesVector[province].type != Land || provincesVector[province].stateId != preset.stateId) { continue; }

                    bestDistance = distance;
                    preset.provinceIndex = province;
                    preset.onMap = true;
                }
            }
        }

        if (preset.onMap && provincesVector[preset.provinceIndex].stateId != preset.stateId) {
            std::cout << std::format("preset_buildings line \"{0}\" stands in province {1}, which is in state {2}, not state {3}\n",
                preset.line, preset.provinceIndex, provincesVector[preset.provinceIndex].stateId, preset.stateId);
        }

        presets.push_back(preset);
    }

    return presets;
}

void WriteBuildings(
    const Path& buildingsFile,
    const Vector<String>& keptLines,
    const Vector<SpawnPoint>& spawnPointsVector,
    const Set<UnsignedInteger16>& statesToRunOnSet,
    const Vector<Province>& provincesVector,
    const Vector<State>& statesVector,
    const PixelMap& pixelMap,
    const Boolean sortBuildingsFile,
    const Vector<PresetBuilding>& presets
) {
    Timestamp generateBuildingsStartTime = std::chrono::steady_clock::now();
    const Boolean runOnEveryState = statesToRunOnSet.empty();

    // Ports go first, so the coastal types placed after them (bunkers, dockyards...)
    // know where the port stands and keep clear of it. Otherwise file order is kept
    Vector<const SpawnPoint*> orderedSpawnPoints;
    orderedSpawnPoints.reserve(spawnPointsVector.size());
    for (const auto& spawnPoint : spawnPointsVector) {
        if (TypeNeedsSeaProvince(spawnPoint.name)) { orderedSpawnPoints.push_back(&spawnPoint); }
    }
    for (const auto& spawnPoint : spawnPointsVector) {
        if (!TypeNeedsSeaProvince(spawnPoint.name)) { orderedSpawnPoints.push_back(&spawnPoint); }
    }

    // Prepare the out file; state id - line
    Vector<std::pair<UnsignedInteger16, String>> lines;
    lines.reserve(keptLines.size() + 96000);
    // A preset written on an earlier run is still in buildings.txt for any state not
    // being regenerated, so drop that copy rather than write the line twice
    Set<String> presetKeys;
    for (const auto& preset : presets) { presetKeys.insert(RemoveStringWhitespace(preset.line)); }

    SizeT keptCount = 0;
    for (const auto& line : keptLines) {
        if (presetKeys.contains(RemoveStringWhitespace(line))) { continue; }
		lines.emplace_back(static_cast<UnsignedInteger16>(std::stoi(line.substr(0, line.find(';')))), line);
        keptCount++;
    }

    // Presets are always written, whether or not their state is being regenerated
    Set<String> presetsWritten;
    for (const auto& preset : presets) {
        if (!presetsWritten.insert(RemoveStringWhitespace(preset.line)).second) { continue; }
        lines.emplace_back(preset.stateId, preset.line);
    }

    // Preset counts per type, by state and by province, so generation can top a quota
    // up rather than add to it
    HashMap<String, SizeT> presetsPerState;
    HashMap<String, SizeT> presetsPerProvince;
    HashMap<UnsignedInteger16, Vector<UnsignedInteger32>> presetPixelsPerState;
    for (const auto& preset : presets) {
        presetsPerState[preset.name + "@" + std::to_string(preset.stateId)]++;
        if (!preset.onMap) { continue; }

        presetsPerProvince[preset.name + "@" + std::to_string(preset.stateId) + ":" + std::to_string(preset.provinceIndex)]++;
        presetPixelsPerState[preset.stateId].push_back(preset.pixel);
    }

	// Loop over every state, skip any we don't need to make buildings for
    for (const auto& state : statesVector) {
        if (!runOnEveryState && !statesToRunOnSet.contains(state.id)) { continue; }

        Boolean hasLand = false;
        for (const auto& provinceIndex : state.provinces) {
            if (provinceIndex >= provincesVector.size()) { continue; }

            const Province& province = provincesVector[provinceIndex];
            if (province.type == Land && !province.pixelIndexes.empty()) { hasLand = true; break; }
        }

        // Nothing of this state is drawn on the map, so there is nowhere to build
        if (!hasLand) { continue; }

        // Every state level model in this state is placed against this one structure,
        // so an arms factory knows where the radar station went and will not stand on
        // top of it. Province level models keep to their own province and are not
        // part of it. Built once per state, because the cost of building it is the
        // same whether one model or forty are placed against it.
        StatePlacements statePlacements;
        statePlacements.Build(pixelMap, provincesVector, state.provinces);

        // Generated models keep clear of the hand placed ones
        if (presetPixelsPerState.contains(state.id)) {
            for (const auto& pixel : presetPixelsPerState.at(state.id)) { statePlacements.Add(pixelMap, pixel); }
        }

        // How many of a type are still needed once the presets are counted
        auto remainingInState = [&](const String& name, const SizeT quota) -> SizeT {
            const auto found = presetsPerState.find(name + "@" + std::to_string(state.id));
            const SizeT preset = found == presetsPerState.end() ? 0 : found->second;
            return quota > preset ? quota - preset : 0;
        };
        auto remainingInProvince = [&](const String& name, const UnsignedInteger16 provinceIndex, const SizeT quota) -> SizeT {
            const auto found = presetsPerProvince.find(name + "@" + std::to_string(state.id) + ":" + std::to_string(provinceIndex));
            const SizeT preset = found == presetsPerProvince.end() ? 0 : found->second;
            return quota > preset ? quota - preset : 0;
        };

        for (const auto& spawnPointPointer : orderedSpawnPoints) {
            const SpawnPoint& spawnPoint = *spawnPointPointer;
            if (spawnPoint.count <= 0) { continue; }

            const SizeT count = static_cast<SizeT>(spawnPoint.count);
            const Boolean needsSea = TypeNeedsSeaProvince(spawnPoint.name);

            // Coastal types that are not ports sit on the shoreline facing the sea like
            // ports do, but always write zero as their sea province
            if (spawnPoint.onlyCoastal && !needsSea) {
                if (!spawnPoint.provincial) {
                    // State scoped: anywhere along the state's coastline
                    Vector<ShoreCandidate> candidates;
                    for (const auto& provinceIndex : state.provinces) {
                        if (provinceIndex < provincesVector.size()) {
                            AddShoreCandidates(pixelMap, provincesVector, provinceIndex, candidates);
                        }
                    }

                    const SizeT stateCount = remainingInState(spawnPoint.name, count);
                    for (SizeT modelIndex = 0; modelIndex < stateCount; modelIndex++) {
                        ShoreCandidate site;
                        if (!TakeShoreCandidate(pixelMap, candidates, statePlacements, site)) { break; }

                        lines.emplace_back(state.id, FormatBuildingLine(
                            pixelMap, state.id, spawnPoint.name, site.landPixel, RotationOutToSea(pixelMap, site), 0));
                    }
                }
                else {
                    // Province scoped: count models along each coastal province's shore
                    for (const auto& provinceIndex : state.provinces) {
                        if (provinceIndex >= provincesVector.size()) { continue; }

                        const Province& province = provincesVector[provinceIndex];
                        if (province.type != Land || province.pixelIndexes.empty() || !province.isCoastal) { continue; }

                        Vector<ShoreCandidate> candidates;
                        AddShoreCandidates(pixelMap, provincesVector, provinceIndex, candidates);

                        const SizeT provinceCount = remainingInProvince(spawnPoint.name, provinceIndex, count);
                        for (SizeT modelIndex = 0; modelIndex < provinceCount; modelIndex++) {
                            ShoreCandidate site;
                            if (!TakeShoreCandidate(pixelMap, candidates, statePlacements, site)) { break; }

                            lines.emplace_back(state.id, FormatBuildingLine(
                                pixelMap, state.id, spawnPoint.name, site.landPixel, RotationOutToSea(pixelMap, site), 0));
                        }
                    }
                }

                continue;
            }

            // State level models scatter across the whole state rather than crowding
            // into one province. Only the port types name a sea province and they are
            // province scoped, so nothing on this path needs one.
            if (!spawnPoint.provincial) {
                for (const auto& pixel : PickStatePlacements(pixelMap, statePlacements, spawnPoint.onlyCoastal, remainingInState(spawnPoint.name, count))) {
                    lines.emplace_back(state.id, FormatBuildingLine(
                        pixelMap, state.id, spawnPoint.name, pixel, RotationForPixel(pixel, spawnPoint.name), 0));
                }

                continue;
            }

            Vector<UnsignedInteger16> targets;
            for (const auto& provinceIndex : state.provinces) {
                if (provinceIndex < provincesVector.size()) { targets.push_back(provinceIndex); }
            }

            for (const auto& provinceIndex : targets) {
                const Province& province = provincesVector[provinceIndex];

                if (province.type != Land || province.pixelIndexes.empty()) { continue; }
                if (spawnPoint.onlyCoastal && !province.isCoastal) { continue; }

                const SizeT provinceCount = remainingInProvince(spawnPoint.name, provinceIndex, count);
                if (provinceCount == 0) { continue; }

                UnsignedInteger16 seaProvince = 0;
                PortSite site;
                Vector<UnsignedInteger32> placements;

				// Port handling
                if (needsSea) {
                    // A port with no sea province crashes the game so skip it
                    seaProvince = GetPortSeaProvince(provincesVector, province);
                    if (seaProvince == 0) { continue; }

                    site = FindPortSite(pixelMap, province, seaProvince);
                    if (!site.found) { continue; }

                    // Find where in the province to place the port
                    placements = SpreadInProvince(pixelMap, provinceIndex, site.landPixel, provinceCount, 24, statePlacements.taken);
                }
                else {
                    placements = PickStatePlacements(pixelMap, statePlacements, false, provinceCount, provinceIndex);
                }

                for (const auto& pixel : placements) {
                    Float64 rotation = 0.0;
					
					if (needsSea) {
						Boolean facingFound = false;
						rotation = RotationTowardsProvince(pixelMap, pixel, seaProvince, portFacingRadius, facingFound);
						if (!facingFound) {
							rotation = RotationFacing(pixelMap, pixel, site.seaPixel);
						}
					}
					else {
						rotation = RotationForPixel(pixel, spawnPoint.name);
					}
					
					rotation += quarterTurn;

                    // Ports are placed outside StatePlacements, so record them there
                    // or later coastal models would land on top of them
                    if (needsSea) { statePlacements.Add(pixelMap, pixel); }

                    lines.emplace_back(state.id, FormatBuildingLine(
                        pixelMap, state.id, spawnPoint.name, pixel, rotation, seaProvince));
                }
            }
        }

        // Handle floating harbours
        for (const auto& provinceIndex : state.provinces) {
            if (provinceIndex >= provincesVector.size()) { continue; }

            const Province& province = provincesVector[provinceIndex];
            if (province.type != Land || province.pixelIndexes.empty()) { continue; }
            if (!province.isCoastal) { continue; }
            if (remainingInProvince(floatingHarbourName, provinceIndex, 1) == 0) { continue; }

            const UnsignedInteger16 seaProvince = GetPortSeaProvince(provincesVector, province);
            if (seaProvince == 0) { continue; }

            const PortSite site = FindPortSite(pixelMap, province, seaProvince);
            if (!site.found) { continue; }

            const UnsignedInteger32 offshore = PushOffshore(pixelMap, site.landPixel, site.seaPixel, seaProvince, floatingHarbourOffshoreDistance);

            Boolean facingFound = false;
            Float64 rotation = RotationTowardsProvince(pixelMap, offshore, provinceIndex, portFacingRadius, facingFound);
            if (!facingFound) { rotation = RotationFacing(pixelMap, offshore, site.landPixel); }

			rotation += quarterTurn;

            lines.emplace_back(state.id, FormatBuildingLine(
                pixelMap, state.id, floatingHarbourName, offshore, rotation, seaProvince, true));
        }
    }

    if (sortBuildingsFile) { std::sort(lines.begin(), lines.end()); }

    // Write the file
    String output;
	const SizeT linesSize = lines.size();
    output.reserve(linesSize * 48);
	
	SizeT outputIndex = 0;
    for (const auto& [stateId, line] : lines) {
		outputIndex++;
        output += line;
		
		if (outputIndex != linesSize) {
			output += "\r\n";
		}
    }

    std::ofstream file(buildingsFile.string(), std::ios::binary);
    if (!file) { FatalError("Could not write " + buildingsFile.string()); }
    file.write(output.data(), static_cast<std::streamsize>(output.size()));
    if (!file) { FatalError("Failed while writing " + buildingsFile.string()); }

    std::cout << std::format("Generated {0} building models and wrote {1} preset building(s) in {2}\n",
        lines.size() - keptCount - presetsWritten.size(), presetsWritten.size(), GetTimeElapsedFromStart(generateBuildingsStartTime));
}

// ----Unit stacks----
// Recreates the game's own map/unitstacks.txt generation. Worked out from a file the
// game generated, so the rules below are reverse engineered, not documented:
//  - Every land and sea province gets stacks; lakes and province 0 get none.
//  - Type 0 (standing) sits on the floored mean of the province's pixels.
//  - The last column is 0.04 x the province's smaller bounding box side, measured in
//    2x2 pixel cells.
//  - Types 1-8 (moving) are one per neighbour (lakes included, then extra
//    adjacencies.csv links), in the order their shared border is first met scanning
//    the map bottom up, capped at 8. Each sits halfway from the centre towards a point
//    on that border. This border point is the one rule not fully solved: the stand-in
//    used here (rounded mean of the longest stretch of shared border) matches the game
//    exactly for a little under half of these stacks and is otherwise a pixel or two out.
//  - Types 9/10 (attacking/defending) sit 0.36 x the cell width either side of the centre.
//  - Types 11-18 (sea only) are the moving stacks pushed out to 1.6x as far.
//  - Type 21 is the centre nudged sideways onto the province, 22-29 copy 1-8 and 30-37
//    copy 11-18.
//  - Type 38 (the victory point and its name) is NOT the game's: the game copies type
//    10, which can land outside a bent province. This tool puts it in the middle of
//    the province instead, always on one of its pixels. This is the one deliberate
//    departure from the game's output.
//  - Heights are the heightmap sampled bilinearly (pixel centres at +0.5), x0.1f, never
//    below sea level. Values are printed the way the game does: converted to fixed point
//    with (int64)(v * 100000.0f) and then cut, not rounded, to two decimals.

String FormatUnitstackValue(const Float32 value) {
    const Float32 scaled = value * 100000.0f;
    SignedInteger64 fixed = static_cast<SignedInteger64>(scaled);
    const Boolean negative = fixed < 0;
    if (negative) { fixed = -fixed; }
    fixed /= 1000;

    Char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%s%lld.%02lld", (negative && fixed != 0) ? "-" : "",
        static_cast<long long>(fixed / 100), static_cast<long long>(fixed % 100));
    return String(buffer);
}

// The heightmap, sampled bilinearly in world coordinates (z counts rows up from the bottom)
Float32 UnitstackHeight(const PixelMap& pixelMap, const Float32 x, const Float32 z) {
    const Float32 fx = x - 0.5f;
    const Float32 fz = z - 0.5f;
    const SignedInteger64 x0 = static_cast<SignedInteger64>(std::floor(fx));
    const SignedInteger64 z0 = static_cast<SignedInteger64>(std::floor(fz));
    const Float32 tx = fx - static_cast<Float32>(x0);
    const Float32 tz = fz - static_cast<Float32>(z0);

    auto sample = [&](SignedInteger64 sx, SignedInteger64 sz) -> Float32 {
        sx %= static_cast<SignedInteger64>(pixelMap.width);
        if (sx < 0) { sx += pixelMap.width; }
        sz = std::clamp<SignedInteger64>(sz, 0, static_cast<SignedInteger64>(pixelMap.height) - 1);
        const SizeT row = pixelMap.height - 1 - static_cast<SizeT>(sz);
        return static_cast<Float32>(pixelMap.heightmap[row * pixelMap.width + static_cast<SizeT>(sx)]);
    };

    const Float32 a = sample(x0, z0), b = sample(x0 + 1, z0), c = sample(x0, z0 + 1), d = sample(x0 + 1, z0 + 1);
    const Float32 value = a * (1.0f - tx) * (1.0f - tz) + b * tx * (1.0f - tz) + c * (1.0f - tx) * tz + d * tx * tz;

    return std::max(static_cast<Float32>(seaLevelHeight), value * 0.1f);
}

struct UnitstackLine {
    UnsignedInteger16 province;
    UnsignedInteger8 type;
    String text;
};

void GenerateUnitstacks(
    const Path& unitstacksFile,
    const Path& existingUnitstacksFile,
    const Path& adjacenciesFile,
    const Vector<Province>& provincesVector,
    const PixelMap& pixelMap,
    const Set<UnsignedInteger16>& provincesToRunOn,
    const Vector<String>& presetLines
) {
    Timestamp startTime = std::chrono::steady_clock::now();

    // Presets: each one replaces whatever line its province and stack type would
    // otherwise get, generated or kept. Checked first so a bad line stops the run
    // before anything is worked out
    HashMap<UnsignedInteger32, UnitstackLine> presets;
    for (const auto& rawLine : presetLines) {
        String line = rawLine;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || CharIsWhitespace(line.back()))) { line.pop_back(); }
        while (!line.empty() && CharIsWhitespace(line.front())) { line.erase(line.begin()); }

        Vector<String> fields;
        SizeT fieldStart = 0;
        while (true) {
            const SizeT semicolon = line.find(';', fieldStart);
            fields.push_back(RemoveStringWhitespace(line.substr(fieldStart, semicolon == String::npos ? String::npos : semicolon - fieldStart)));
            if (semicolon == String::npos) { break; }
            fieldStart = semicolon + 1;
        }

        if (fields.size() != 7) {
            FatalError(std::format("preset_unitstacks line \"{0}\" should have 7 ';' separated fields, has {1}", line, fields.size()));
        }
        if (!StringCanBecomeInteger(fields[0]) || fields[0][0] == '-' || fields[0].size() > 5 || std::stoi(fields[0]) >= static_cast<int>(provincesVector.size())) {
            FatalError(std::format("preset_unitstacks line \"{0}\" does not start with a valid province id", line));
        }
        if (!StringCanBecomeInteger(fields[1]) || fields[1][0] == '-' || fields[1].size() > 3 || std::stoi(fields[1]) > 255) {
            FatalError(std::format("preset_unitstacks line \"{0}\" second field should be the stack type (0-38)", line));
        }
        for (SizeT i = 2; i < 7; i++) {
            if (!StringCanBecomeFloat(fields[i]) && !StringCanBecomeInteger(fields[i])) {
                FatalError(std::format("preset_unitstacks line \"{0}\" field {1} (\"{2}\") is not a number", line, i + 1, fields[i]));
            }
        }

        const UnsignedInteger16 province = static_cast<UnsignedInteger16>(std::stoi(fields[0]));
        const UnsignedInteger8 type = static_cast<UnsignedInteger8>(std::stoi(fields[1]));
        const UnsignedInteger32 key = (static_cast<UnsignedInteger32>(province) << 8) | type;

        if (presets.contains(key)) {
            std::cout << std::format("preset_unitstacks has more than one line for province {0} type {1}; using the last one\n", province, type);
        }
        presets[key] = { province, type, line };
    }
    const Boolean runOnEveryProvince = provincesToRunOn.empty();
    const SizeT provinceCount = provincesVector.size();
    const UnsignedInteger32 width = pixelMap.width;
    const UnsignedInteger32 height = pixelMap.height;

    // World coordinates of a pixel index (pixel rows are stored top down)
    auto worldX = [&](const UnsignedInteger32 pixel) -> SignedInteger64 { return pixel % width; };
    auto worldZ = [&](const UnsignedInteger32 pixel) -> SignedInteger64 { return static_cast<SignedInteger64>(height - 1 - pixel / width); };

    // Per province: centre and cell (2x2 pixel) extents
    struct Info { SignedInteger64 centreX = 0, centreZ = 0, cellsWide = 0, cellsHigh = 0; Boolean valid = false; };
    Vector<Info> info(provinceCount);
    for (SizeT p = 0; p < provinceCount; p++) {
        const auto& pixels = provincesVector[p].pixelIndexes;
        if (pixels.empty()) { continue; }

        SignedInteger64 sumX = 0, sumZ = 0;
        SignedInteger64 minX = width, maxX = -1, minZ = height, maxZ = -1;
        for (const auto& pixel : pixels) {
            const SignedInteger64 x = worldX(pixel), z = worldZ(pixel);
            sumX += x; sumZ += z;
            minX = std::min(minX, x); maxX = std::max(maxX, x);
            minZ = std::min(minZ, z); maxZ = std::max(maxZ, z);
        }

        const SignedInteger64 n = static_cast<SignedInteger64>(pixels.size());
        info[p].centreX = sumX / n;
        info[p].centreZ = sumZ / n;
        info[p].cellsWide = maxX / 2 - minX / 2 + 1;
        info[p].cellsHigh = maxZ / 2 - minZ / 2 + 1;
        info[p].valid = true;
    }

    auto wanted = [&](const SizeT p) -> Boolean {
        return p != 0 && p < provinceCount && info[p].valid && provincesVector[p].type != Lake &&
            (runOnEveryProvince || provincesToRunOn.contains(static_cast<UnsignedInteger16>(p)));
    };

    // Border pixels for every (province, neighbour) pair, in bottom up scan order, each
    // pixel once per neighbour. Only collected for provinces being generated and for
    // the reverse side of their pairs, which decides the neighbour order
    HashMap<UnsignedInteger32, Vector<UnsignedInteger32>> borders;
    HashMap<UnsignedInteger16, Vector<UnsignedInteger16>> neighbourOrder;
    for (SignedInteger64 z = 0; z < static_cast<SignedInteger64>(height); z++) {
        const SizeT row = height - 1 - static_cast<SizeT>(z);
        for (UnsignedInteger32 x = 0; x < width; x++) {
            const UnsignedInteger32 pixel = static_cast<UnsignedInteger32>(row * width + x);
            const UnsignedInteger16 p = pixelMap.provinceIdMap[pixel];

            UnsignedInteger16 seen[4]; SizeT seenCount = 0;
            const SignedInteger64 candidates[4] = {
                static_cast<SignedInteger64>(row * width + (x + 1) % width),
                static_cast<SignedInteger64>(row * width + (x + width - 1) % width),
                z + 1 < static_cast<SignedInteger64>(height) ? static_cast<SignedInteger64>((row - 1) * width + x) : -1,
                z > 0 ? static_cast<SignedInteger64>((row + 1) * width + x) : -1
            };

            for (const auto& candidate : candidates) {
                if (candidate < 0) { continue; }
                const UnsignedInteger16 q = pixelMap.provinceIdMap[candidate];
                if (q == p || std::find(seen, seen + seenCount, q) != seen + seenCount) { continue; }
                seen[seenCount++] = q;

                if (!wanted(p) && !wanted(q)) { continue; }

                // The first time either side of this border is met fixes q's place in
                // p's list and p's place in q's list
                const UnsignedInteger32 key = (static_cast<UnsignedInteger32>(p) << 16) | q;
                const UnsignedInteger32 reverseKey = (static_cast<UnsignedInteger32>(q) << 16) | p;
                if (!borders.contains(key) && !borders.contains(reverseKey)) {
                    neighbourOrder[p].push_back(q);
                    neighbourOrder[q].push_back(p);
                }
                borders[key].push_back(pixel);
            }
        }
    }

    // Extra neighbours from adjacencies.csv, in file order
    HashMap<UnsignedInteger16, Vector<UnsignedInteger16>> extraNeighbours;
    {
        std::ifstream file(adjacenciesFile.string());
        String line;
        Boolean header = true;
        while (std::getline(file, line)) {
            if (header) { header = false; continue; }
            if (!line.empty() && line.back() == '\r') { line.pop_back(); }

            const SizeT first = line.find(';');
            if (first == String::npos) { continue; }
            const SizeT second = line.find(';', first + 1);

            const String fromString = RemoveStringWhitespace(line.substr(0, first));
            const String toString = RemoveStringWhitespace(line.substr(first + 1, second == String::npos ? String::npos : second - first - 1));
            if (!StringCanBecomeInteger(fromString) || !StringCanBecomeInteger(toString)) { continue; }

            const SignedInteger64 from = std::stoll(fromString), to = std::stoll(toString);
            if (from < 0 || to < 0 || from >= static_cast<SignedInteger64>(provinceCount) || to >= static_cast<SignedInteger64>(provinceCount)) { continue; }

            const UnsignedInteger16 a = static_cast<UnsignedInteger16>(from), b = static_cast<UnsignedInteger16>(to);
            auto add = [&](const UnsignedInteger16 p, const UnsignedInteger16 q) {
                auto& list = extraNeighbours[p];
                if (std::find(list.begin(), list.end(), q) == list.end()) { list.push_back(q); }
            };
            add(a, b); add(b, a);
        }
    }

    // The point on the border with q that p's moving stack heads towards
    auto borderTarget = [&](const UnsignedInteger16 p, const UnsignedInteger16 q, const SignedInteger64 cx, const SignedInteger64 cz) -> std::pair<Float64, Float64> {
        const Vector<UnsignedInteger32>& pixels = borders.at((static_cast<UnsignedInteger32>(p) << 16) | q);

        // Longest 8-connected stretch of it (the first one found on a tie)
        HashMap<UnsignedInteger32, SignedInteger32> component;
        for (const auto& pixel : pixels) { component[pixel] = -1; }

        SignedInteger32 best = -1; SizeT bestSize = 0; Float64 bestX = 0, bestZ = 0;
        SignedInteger32 componentIndex = 0;
        for (const auto& start : pixels) {
            if (component[start] != -1) { continue; }

            Vector<UnsignedInteger32> stack{ start };
            component[start] = componentIndex;
            SizeT size = 0;
            const SignedInteger64 originX = worldX(start);
            Float64 sumX = 0, sumZ = 0;

            while (!stack.empty()) {
                const UnsignedInteger32 pixel = stack.back(); stack.pop_back();
                size++;

                // Unwrap across the map seam relative to where the stretch started
                SignedInteger64 x = worldX(pixel);
                if (x - originX > static_cast<SignedInteger64>(width / 2)) { x -= width; }
                else if (originX - x > static_cast<SignedInteger64>(width / 2)) { x += width; }
                sumX += static_cast<Float64>(x); sumZ += static_cast<Float64>(worldZ(pixel));

                const SizeT row = pixel / width, column = pixel % width;
                for (SignedInteger32 dr = -1; dr <= 1; dr++) {
                    const SignedInteger64 r = static_cast<SignedInteger64>(row) + dr;
                    if (r < 0 || r >= static_cast<SignedInteger64>(height)) { continue; }
                    for (SignedInteger32 dc = -1; dc <= 1; dc++) {
                        if (dr == 0 && dc == 0) { continue; }
                        const SizeT c = (column + width + dc) % width;
                        const UnsignedInteger32 next = static_cast<UnsignedInteger32>(static_cast<SizeT>(r) * width + c);
                        auto found = component.find(next);
                        if (found == component.end() || found->second != -1) { continue; }
                        found->second = componentIndex;
                        stack.push_back(next);
                    }
                }
            }

            if (size > bestSize) { bestSize = size; best = componentIndex; bestX = sumX / size; bestZ = sumZ / size; }
            componentIndex++;
        }
        (void)best;

        // Rounded half away from the centre
        auto roundAway = [](const Float64 offset) -> Float64 {
            return offset < 0 ? -std::floor(-offset + 0.5) : std::floor(offset + 0.5);
        };
        return { static_cast<Float64>(cx) + roundAway(bestX - cx), static_cast<Float64>(cz) + roundAway(bestZ - cz) };
    };

    Vector<UnitstackLine> lines;
    lines.reserve(runOnEveryProvince ? provinceCount * 20 : provincesToRunOn.size() * 20 + 300000);

    for (SizeT index = 1; index < provinceCount; index++) {
        if (!wanted(index)) { continue; }
        const UnsignedInteger16 p = static_cast<UnsignedInteger16>(index);
        const Info& province = info[p];
        const Boolean sea = provincesVector[p].type == Sea;

        const SignedInteger64 cx = province.centreX, cz = province.centreZ;
        const Float32 centreX = static_cast<Float32>(cx), centreZ = static_cast<Float32>(cz);
        const Float32 lastColumn = static_cast<Float32>(static_cast<Float64>(std::min(province.cellsWide, province.cellsHigh)) * 0.04);

        auto emit = [&](const UnsignedInteger8 type, const Float32 x, const Float32 z, const Float32 rotation) {
            String text = std::to_string(p) + ";" + std::to_string(type) + ";" + FormatUnitstackValue(x) + ";" +
                FormatUnitstackValue(UnitstackHeight(pixelMap, x, z)) + ";" + FormatUnitstackValue(z) + ";" +
                FormatUnitstackValue(rotation) + ";" + FormatUnitstackValue(lastColumn);
            lines.push_back({ p, type, std::move(text) });
        };

        // Moving targets: touching neighbours in border order, then adjacencies.csv links
        Vector<std::pair<Float64, Float64>> targets;
        Set<UnsignedInteger16> touching;
        if (neighbourOrder.contains(p)) {
            for (const auto& q : neighbourOrder.at(p)) {
                touching.insert(q);
                if (targets.size() < 8) { targets.push_back(borderTarget(p, q, cx, cz)); }
            }
        }
        if (extraNeighbours.contains(p)) {
            for (const auto& q : extraNeighbours.at(p)) {
                if (touching.contains(q) || q >= provinceCount || !info[q].valid || targets.size() >= 8) { continue; }
                targets.push_back({ std::floor((static_cast<Float64>(cx) + info[q].centreX) / 2.0), std::floor((static_cast<Float64>(cz) + info[q].centreZ) / 2.0) });
            }
        }

        struct Moving { Float32 x, z, rotation; };
        Vector<Moving> moving;
        for (const auto& [targetX, targetZ] : targets) {
            const Float32 x = centreX + static_cast<Float32>(targetX - cx) * 0.5f;
            const Float32 z = centreZ + static_cast<Float32>(targetZ - cz) * 0.5f;
            const Float32 dx = x - centreX, dz = z - centreZ;
            const Float32 rotation = 1.57079632679f - std::atan2(-dz, dx);
            moving.push_back({ x, z, rotation });
        }

        const Float32 attackOffset = static_cast<Float32>(province.cellsWide) * 0.36f;
        const Float32 attackerX = static_cast<Float32>(static_cast<Float64>(cx) - static_cast<Float64>(province.cellsWide) * 0.36);
        const Float32 defenderX = centreX + attackOffset;

        emit(0, centreX, centreZ, 0.0f);
        for (SizeT i = 0; i < moving.size(); i++) { emit(static_cast<UnsignedInteger8>(1 + i), moving[i].x, moving[i].z, moving[i].rotation); }
        emit(9, attackerX, centreZ, 1.57079632679f);
        emit(10, defenderX, centreZ, -1.57079632679f);
        if (sea) {
            for (SizeT i = 0; i < moving.size(); i++) {
                emit(static_cast<UnsignedInteger8>(11 + i), centreX + 1.6f * (moving[i].x - centreX), centreZ + 1.6f * (moving[i].z - centreZ), moving[i].rotation);
            }
        }

        SignedInteger64 nudgedX = cx;
        if (!sea) {
            const SizeT row = height - 1 - static_cast<SizeT>(cz);
            for (const SignedInteger64 dx : { -3, 3, -2, 2, -1, 1 }) {
                const SizeT column = static_cast<SizeT>((cx + dx + width) % width);
                if (pixelMap.provinceIdMap[row * width + column] == p) { nudgedX = cx + dx; break; }
            }
        }
        emit(21, static_cast<Float32>(nudgedX), centreZ, 0.0f);

        for (SizeT i = 0; i < moving.size(); i++) { emit(static_cast<UnsignedInteger8>(22 + i), moving[i].x, moving[i].z, moving[i].rotation); }
        if (sea) {
            for (SizeT i = 0; i < moving.size(); i++) {
                emit(static_cast<UnsignedInteger8>(30 + i), centreX + 1.6f * (moving[i].x - centreX), centreZ + 1.6f * (moving[i].z - centreZ), moving[i].rotation);
            }
        }
        // The victory point (and its name, which is drawn from it) goes in the middle of
        // the province and always on it. The plain centre of mass can fall outside a bent
        // or hollow province, and the deepest pixel can sit at one end of a long thin one,
        // so take the pixels that are well inside (at least 60% as far from the border as
        // the deepest one) and of those the one nearest the centre of mass
        Float32 victoryPointX = centreX, victoryPointZ = centreZ;
        {
            const auto& pixels = provincesVector[p].pixelIndexes;
            const UnsignedInteger16 deepest = provincesVector[p].interiorPixelDepth;
            const UnsignedInteger16 minimumDepth = std::max<UnsignedInteger16>(1,
                static_cast<UnsignedInteger16>(std::ceil(static_cast<Float64>(deepest) * 0.6)));

            // Exact centre of mass, unwrapped across the map seam around the first pixel
            const SignedInteger64 originX = worldX(pixels.front());
            auto unwrapX = [&](SignedInteger64 x) -> SignedInteger64 {
                if (x - originX > static_cast<SignedInteger64>(width / 2)) { x -= width; }
                else if (originX - x > static_cast<SignedInteger64>(width / 2)) { x += width; }
                return x;
            };
            Float64 meanX = 0, meanZ = 0;
            for (const auto& pixel : pixels) { meanX += static_cast<Float64>(unwrapX(worldX(pixel))); meanZ += static_cast<Float64>(worldZ(pixel)); }
            meanX /= static_cast<Float64>(pixels.size());
            meanZ /= static_cast<Float64>(pixels.size());

            Boolean found = false;
            Float64 bestDistance = 0;
            UnsignedInteger32 bestPixel = 0;
            for (const auto& pixel : pixels) {
                if (pixelMap.borderDistance[pixel] < minimumDepth) { continue; }

                const Float64 dx = static_cast<Float64>(unwrapX(worldX(pixel))) - meanX;
                const Float64 dz = static_cast<Float64>(worldZ(pixel)) - meanZ;
                const Float64 distance = dx * dx + dz * dz;

                // Ties go to the lower pixel index, so every run picks the same spot
                if (!found || distance < bestDistance || (distance == bestDistance && pixel < bestPixel)) {
                    found = true; bestDistance = distance; bestPixel = pixel;
                }
            }

            if (found) {
                victoryPointX = static_cast<Float32>(worldX(bestPixel));
                victoryPointZ = static_cast<Float32>(worldZ(bestPixel));
            }
        }
        emit(38, victoryPointX, victoryPointZ, -1.57079632679f);
    }

    const SizeT generatedCount = lines.size();

    // Running on chosen provinces only: every other province keeps its existing lines
    if (!runOnEveryProvince) {
        std::ifstream file(existingUnitstacksFile.string());
        if (!file) { FatalError("Could not read " + existingUnitstacksFile.string() + " to keep the provinces not being regenerated"); }
        String line;
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') { line.pop_back(); }
            const SizeT first = line.find(';');
            if (first == String::npos) { continue; }
            const SizeT second = line.find(';', first + 1);
            if (second == String::npos) { continue; }

            const String provinceString = RemoveStringWhitespace(line.substr(0, first));
            const String typeString = RemoveStringWhitespace(line.substr(first + 1, second - first - 1));
            if (!StringCanBecomeInteger(provinceString) || !StringCanBecomeInteger(typeString)) { continue; }

            const UnsignedInteger16 province = static_cast<UnsignedInteger16>(std::stoi(provinceString));
            if (provincesToRunOn.contains(province)) { continue; }
            lines.push_back({ province, static_cast<UnsignedInteger8>(std::stoi(typeString)), line });
        }
    }

    // Swap in the presets
    if (!presets.empty()) {
        std::erase_if(lines, [&](const UnitstackLine& line) {
            return presets.contains((static_cast<UnsignedInteger32>(line.province) << 8) | line.type);
        });
        for (const auto& [key, preset] : presets) { lines.push_back(preset); }
    }

    // The game's order: by type, then by province
    std::stable_sort(lines.begin(), lines.end(), [](const UnitstackLine& a, const UnitstackLine& b) {
        return a.type != b.type ? a.type < b.type : a.province < b.province;
    });

    String output;
    output.reserve(lines.size() * 40);
    for (const auto& line : lines) { output += line.text; output += '\n'; }

    std::ofstream file(unitstacksFile.string(), std::ios::binary);
    if (!file) { FatalError("Could not write " + unitstacksFile.string()); }
    file.write(output.data(), static_cast<std::streamsize>(output.size()));

    std::cout << std::format("Generated {0} unit stacks and wrote {1} preset unit stack(s) in {2}\n", generatedCount, presets.size(), GetTimeElapsedFromStart(startTime));
}

int main() {
    Timestamp startTime = std::chrono::steady_clock::now();
	
	// Define type names
	const HashMap<String, TypeEnum> typeMap = {
		{ "land", Land },
		{ "lake", Lake },
		{ "sea", Sea }
	};
	const Vector<String> localisedTypeNames = { "land", "lake", "sea" };

	// Get the mod directory and load the JSON file
	Path modDirectory = std::filesystem::current_path().parent_path().parent_path();
    Path vanillaDirectory;
    Vector<UnsignedInteger16> statesToRunOn;
    Boolean sortBuildingsFile = false;
    Vector<String> presetLines;
    Boolean generateBuildings = true;
    Boolean generateUnitstacks = false;
    Vector<UnsignedInteger16> unitstackProvinces;
    Vector<String> presetUnitstackLines;
    LoadDataFromJson("inputs.json", vanillaDirectory, statesToRunOn, sortBuildingsFile, presetLines,
        generateBuildings, generateUnitstacks, unitstackProvinces, presetUnitstackLines);
    const Set<UnsignedInteger16> statesToRunOnSet(statesToRunOn.begin(), statesToRunOn.end());

    // Load the mod's replace directories
    Set<String> modReplaceDirectories = LoadReplacePathsFromModFile(modDirectory);

    // Load all of the spawn points we'll need to write for
    Vector<SpawnPoint> spawnPointsVector;
    Set<String> autoGenerationDisabledSet;
    if (generateBuildings) {
        LoadBuildings(
            GetGameFiles(vanillaDirectory, modDirectory, modReplaceDirectories, "common/buildings", ".txt", 4),
            spawnPointsVector,
            autoGenerationDisabledSet
        );
    }

    /*
    for (const auto& spawnPoint : spawnPointsVector) {
        std::cout << std::format("{0}:\n - Count: {1}\n - Provincial: {2}\n - Coastal: {3}\n - Disable Auto Nudging: {4}\n\n",
            spawnPoint.name, spawnPoint.count, spawnPoint.provincial, spawnPoint.onlyCoastal, spawnPoint.disableAutoNudging);
    }
    */

    // Load provinces from definition.csv
    Vector<Province> provincesVector = LoadProvinces(
        GetGameFile(vanillaDirectory, modDirectory, modReplaceDirectories, "map/definition.csv"),
        typeMap
    );

    // Create an RGB -> index map for provinces
	HashMap<UnsignedInteger32, UnsignedInteger16> provinceColourToIndexMap;
	{
		UnsignedInteger16 provinceIndex = 0;
		for (const auto& province : provincesVector) {
			provinceColourToIndexMap[province.colour.ToInteger()] = provinceIndex++;
		}
	}

    // Load the map from provinces.bmp and heightmap.bmp
    PixelMap pixelMap = PixelMap(
        GetGameFile(vanillaDirectory, modDirectory, modReplaceDirectories, "map/provinces.bmp"),
        GetGameFile(vanillaDirectory, modDirectory, modReplaceDirectories, "map/heightmap.bmp"),
        provincesVector,
        provinceColourToIndexMap
    );

    // Get the province interiors (the victory point placement needs the border distances)
    FindProvinceInteriors(provincesVector, pixelMap);

    if (generateUnitstacks) {
        GenerateUnitstacks(
            modDirectory / "map/unitstacks.txt",
            unitstackProvinces.empty() ? Path() : GetGameFile(vanillaDirectory, modDirectory, modReplaceDirectories, "map/unitstacks.txt"),
            GetGameFile(vanillaDirectory, modDirectory, modReplaceDirectories, "map/adjacencies.csv"),
            provincesVector,
            pixelMap,
            Set<UnsignedInteger16>(unitstackProvinces.begin(), unitstackProvinces.end()),
            presetUnitstackLines
        );
    }

    if (!generateBuildings) { return 0; }

    // Update province coastal status
    UpdateCoastalStatuses(provincesVector, pixelMap);


    // Load state files
    Vector<State> statesVector;
    LoadStateFiles(
        GetGameFiles(vanillaDirectory, modDirectory, modReplaceDirectories, "history/states", ".txt", 1500),
        provincesVector,
        statesVector
    );

    Vector<String> keptLines = LoadBuildingsToKeep(
        GetGameFile(vanillaDirectory, modDirectory, modReplaceDirectories, "map/buildings.txt"),
        statesToRunOnSet,
        autoGenerationDisabledSet
    );

    const Vector<PresetBuilding> presets = ParsePresetBuildings(presetLines, provincesVector, pixelMap);

    std::cout << "Building files took " << GetTimeElapsedFromStart(startTime) << " to load.\n";


    WriteBuildings(
        modDirectory / "map/buildings.txt",
        keptLines,
        spawnPointsVector,
        statesToRunOnSet,
        provincesVector,
        statesVector,
        pixelMap,
        sortBuildingsFile,
        presets
    );

	return 0;
}
