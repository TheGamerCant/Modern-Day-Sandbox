#include "functions.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <random>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "data_types.hpp"


[[noreturn]] void FATALERROR(const String& msg, const char* file, int line) {
    std::cerr << "Fatal error at " << file << ":" << line << ": " << msg << "\n";
    std::exit(EXIT_FAILURE);
}

Boolean CharIsCapitalOrNumber(const Char c) { return (c >= 48 && c <= 57) || (c >= 65 && c <= 90); }
Boolean CharIsCapital(const Char c) { return c >= 65 && c <= 90; }
Boolean CharIsLower(const Char c) { return c >= 97 && c <= 122; }
Boolean CharIsNumber(const Char c) { return c >= 48 && c <= 57; }

String RemoveQuotes(String str) {
    Char first = str.front();
    Char last = str.back();

    // '"' & '\''
    if ((first == 34 && last == 34) || (first == 39 && last == 39)) { str = str.substr(1, str.size() - 2); }
    return str;
}

String ForwardToBackslashes(String str) { 
    for (char& c : str) { if (c == 47) { c = 92; } } 
    return str;
}

String ToUpper(String str) {
    std::transform(str.begin(), str.end(), str.begin(),
        [](unsigned char c) { return std::tolower(c); });
    return str;
}
String ToLower(String str) {
    std::transform(str.begin(), str.end(), str.begin(),
        [](unsigned char c) { return std::tolower(c); });
    return str;
}

Boolean StringCanBecomeInteger(const String& str) {
    SizeT stringLength = str.size();
    for (SizeT i = 0; i < stringLength; ++i) { 
        if (i == 0 && !CharIsNumber(str[i]) && str[i] != 43 && str[i] != 45) return false; 
        else if (!CharIsNumber(str[i])) return false; 
    }
    return true;
}
Boolean StringCanBecomeFloat(const String& str) {
    if (str.ends_with(".") || str.ends_with("+") || str.ends_with("-")) return false;

    SizeT stringLength = str.size(); 
    UnsignedInteger64 dotCount = 0;
    for (SizeT i = 0; i < stringLength; ++i) { 
        if (i == 0 && !CharIsNumber(str[i]) && str[i] != 43 && str[i] != 45) return false;
        else if (i == 0 && (str[i] == 43 || str[i] == 45) && str.length() > 1) { 
            if (str[1] == 46) return false; 
        }
        else if (i > 0 && str[i] == 46) { if (dotCount > 0) { return false; } dotCount++; }
        else if (i > 0 && !CharIsNumber(str[i])) return false;
    }
    return true;
}

Vector<Path> GetGameFiles(const Path& modDirectory, String folderPath, const Vector<String>& fileTypes, UnsignedInteger16 reserve) {
    Vector<Path> filesReturnVector;
    filesReturnVector.reserve(reserve);

    const Path modFolder = modDirectory / folderPath;
    const Boolean modFolderExists = std::filesystem::exists(modFolder) && std::filesystem::is_directory(modFolder);

    if (!modFolderExists) { FatalError(modFolder.string() + " does not exist."); }

    else {
        SizeT fileCount = 0;
        for (const auto& entry : std::filesystem::directory_iterator(modFolder)) { if (entry.is_regular_file()) { ++fileCount; } }
        filesReturnVector.reserve(fileCount);

        for (const auto& file : std::filesystem::directory_iterator(modFolder)) {
            if (file.is_regular_file() && std::find(fileTypes.begin(), fileTypes.end(), file.path().extension()) != fileTypes.end()) {
                filesReturnVector.emplace_back(file.path());
            }
        }
    }

    return filesReturnVector;
}

Vector<Path> GetGameFiles(const Path& modDirectory, String folderPath, const String& fileType, UnsignedInteger16 reserve) {
    Vector<Path> filesReturnVector;
    filesReturnVector.reserve(reserve);

    const Path modFolder = modDirectory / folderPath;
    const Boolean modFolderExists = std::filesystem::exists(modFolder) && std::filesystem::is_directory(modFolder);

    if (!modFolderExists) { FatalError(modFolder.string() + " does not exist."); }

    else {
        SizeT fileCount = 0;
        for (const auto& entry : std::filesystem::directory_iterator(modFolder)) { if (entry.is_regular_file()) { ++fileCount; } }
        filesReturnVector.reserve(fileCount);

        for (const auto& file : std::filesystem::directory_iterator(modFolder)) {
            if (file.is_regular_file() && file.path().extension() == fileType) {
                filesReturnVector.emplace_back(file.path());
            }
        }
    }

    return filesReturnVector;
}

Vector<Path> GetGameFiles(const Path& modDirectory, String folderPath, UnsignedInteger16 reserve) {
	Vector<Path> filesReturnVector;
    filesReturnVector.reserve(reserve);

    const Path modFolder = modDirectory / folderPath;
    const Boolean modFolderExists = std::filesystem::exists(modFolder) && std::filesystem::is_directory(modFolder);

    if (!modFolderExists) { FatalError(modFolder.string() + " does not exist."); }

    else {
        SizeT fileCount = 0;
        for (const auto& entry : std::filesystem::directory_iterator(modFolder)) { if (entry.is_regular_file()) { ++fileCount; } }
        filesReturnVector.reserve(fileCount);

        for (const auto& file : std::filesystem::directory_iterator(modFolder)) {
            if (file.is_regular_file()) {
                filesReturnVector.emplace_back(file.path());
            }
        }
    }

    return filesReturnVector;
}

Path GetGameFile(const Path& modDirectory, String path) {
    const Path modPath = modDirectory / path;
	
    if (!std::filesystem::exists(modPath) || !std::filesystem::is_regular_file(modPath)) { FatalError(modPath.string() + " does not exist."); }

    return modPath;
}

String LoadFileToString(const String& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) FatalError("Failed to open file: " + filename);

    HashMap<String, String> variables;
    std::ostringstream result;
    std::string line;

    while (std::getline(file, line)) {
        Boolean inSingleQuotes = false;
        Boolean inDoubleQuotes = false;

        String processedLine;
        processedLine.reserve(line.size());

        for (SizeT i = 0; i < line.size(); ++i) {
            Char c = line[i];

            if (c == '\'' && !inDoubleQuotes && (i == 0 || line[i - 1] != '\\'))
                inSingleQuotes = !inSingleQuotes;
            else if (c == '"' && !inSingleQuotes && (i == 0 || line[i - 1] != '\\'))
                inDoubleQuotes = !inDoubleQuotes;

            if (c == '#' && !inSingleQuotes && !inDoubleQuotes)
                break;

            processedLine += c;
        }

        //Trim whitespace (This is for variables won't get added to result)
        auto trim = [](String& s) {
            const auto start = s.find_first_not_of(" \t\r\n");
            const auto end = s.find_last_not_of(" \t\r\n");
            s = (start == String::npos) ? "" : s.substr(start, end - start + 1);
            };
        trim(processedLine);

        //Handle variable definition
        if (!processedLine.empty() && processedLine[0] == '@') {
            SizeT eq = processedLine.find('=');
            if (eq != String::npos) {
                String varName = processedLine.substr(1, eq - 1);
                String varValue = processedLine.substr(eq + 1);
                trim(varName);
                trim(varValue);
                variables[varName] = varValue;
            }
            continue;
        }

        //Replace variable references outside quotes
        for (const auto& [name, value] : variables) {
            String token = "@" + name;
            SizeT pos = 0;
            while ((pos = processedLine.find(token, pos)) != String::npos) {
                processedLine.replace(pos, token.size(), value);
                pos += value.size();
            }
        }

        result << processedLine << '\n';
    }

    return result.str();
}

//                                    32 = ' ', 10 = '\n', 9 = '\t', 11 = '\v', 12 = '\f', 13 = '\r'
Boolean CharIsWhitespace(Char c) { return c == 32 || (c >= 9 && c <= 13); }

String RemoveStringWhitespace(const String& stringIn) {
    SizeT stringLength = stringIn.size();

    Char* returnCharArray = new Char[stringLength + 2];
    SizeT returnStringSize = 0;
    Boolean inWhitespace = false;
    Boolean started = false;
    Boolean inQuotation = false;

    for (Char c : stringIn) {
        if (c == 34) inQuotation = !inQuotation;

        if (CharIsWhitespace(c) && !inQuotation) {
            if (started && !inWhitespace) {
                returnCharArray[returnStringSize++] = 32;
                inWhitespace = true;
            }
        }
        else {
            returnCharArray[returnStringSize++] = c;
            inWhitespace = false;
            started = true;
        }
    }

    if (returnStringSize > 0 && returnCharArray[returnStringSize - 1] == 32) { --returnStringSize; }

    returnCharArray[returnStringSize] = 0;
    String returnString(returnCharArray);
    delete[] returnCharArray;

    return returnString;
}

//Same as previous code, but also removes all whitespaces that border characters '=', '{', '}'
static String PrepareStringForParse(const String& stringIn) {
    String processedString = RemoveStringWhitespace(stringIn);
    SizeT stringLength = processedString.size();

    Char* returnCharArray = new Char[stringLength + 3];
    SizeT returnStringSize = 0;
    Boolean inQuotation = false;

    auto IgnoreChar = [](Char c) {
        //          =           {           }
        return c == 61 || c == 123 || c == 125;
    };

    for (SizeT i = 0; i < stringLength; ++i) {
        Char c = processedString[i];

        if (c == 34) inQuotation = !inQuotation;

        //If whitespace - if character to our left or right is '={}', don't write the whitespace
        if (c == 32 && !inQuotation) {
            Char next = 0;
            SizeT j = i + 1;
            while (j < stringLength && CharIsWhitespace(processedString[j]))
                ++j;
            if (j < stringLength)
                next = processedString[j];

            if (IgnoreChar(next))
                continue;

            if (returnStringSize > 0 && IgnoreChar(returnCharArray[returnStringSize - 1]))
                continue;


            returnCharArray[returnStringSize++] = c;
        }
        else {
            returnCharArray[returnStringSize++] = c;
        }
    }

    returnCharArray[returnStringSize] = 0;
    String returnString(returnCharArray);
    delete[] returnCharArray;

    return returnString;
}

HashMap<String, String> ParseStringForPairsMapUnique(const String& stringIn) {
    HashMap<String, String> returnMap;

    String processingString = PrepareStringForParse(stringIn);
    SizeT stringLength = processingString.size();

    Char* keyArray = new Char[stringLength + 3]; keyArray[0] = 0;
    Char* valueArray = new Char[stringLength + 3]; valueArray[0] = 0;
    UnsignedInteger64 currentIndex = 0;
    UnsignedInteger64 bracketCount = 0;
    Boolean onValue = false;
    Boolean inQuotation = false;

    //If squiggly bracket - ignore, if space - switch, else add to string
    for (Char c : processingString) {
        if (c == 34) inQuotation = !inQuotation;

        if (!onValue){
            if ((c == 32 || c == 61) && !inQuotation) {
                keyArray[currentIndex++] = 0;
                onValue = true;
                currentIndex = 0;
            }
            else {
                keyArray[currentIndex++] = c;
            }
        }
        else {
            if (c == 123 && !inQuotation) {
                ++bracketCount;
                if (bracketCount > 1) {
                    valueArray[currentIndex++] = c;
                }
            }
            else if (c == 125 && !inQuotation) {
                --bracketCount;

                if (bracketCount == 0) {
                    valueArray[currentIndex++] = 0;
                    onValue = false;
                    currentIndex = 0;
                    returnMap[String(keyArray)] = String(valueArray);
                }
                else {
                    valueArray[currentIndex++] = c;
                }
            }
            else if (c == 32 && !inQuotation && bracketCount == 0) {
                valueArray[currentIndex++] = 0;
                onValue = false;
                currentIndex = 0;
                returnMap[String(keyArray)] = String(valueArray);
            }
            else {
                valueArray[currentIndex++] = c;
            }
        }
    }

    if (currentIndex > 0) {
        valueArray[currentIndex++] = 0;
        returnMap[String(keyArray)] = String(valueArray);
    }

    delete[] keyArray;
    delete[] valueArray;
    return returnMap;
}

HashMap<String, Vector<String>> ParseStringForPairsMapRepeat(const String& stringIn) {
    HashMap<String, Vector<String>> returnMap;

    String processingString = PrepareStringForParse(stringIn);
    SizeT stringLength = processingString.size();

    Char* keyArray = new Char[stringLength + 3]; keyArray[0] = 0;
    Char* valueArray = new Char[stringLength + 3]; valueArray[0] = 0;
    UnsignedInteger64 currentIndex = 0;
    UnsignedInteger64 bracketCount = 0;
    Boolean onValue = false;
    Boolean inQuotation = false;

    //If squiggly bracket - ignore, if space - switch, else add to string
    for (Char c : processingString) {
        if (c == 34) inQuotation = !inQuotation;

        if(!onValue) {
            if ((c == 32 || c == 61) && !inQuotation) {
                keyArray[currentIndex++] = 0;
                onValue = true;
                currentIndex = 0;
            }
            else {
                keyArray[currentIndex++] = c;
            }
        }
        else {
            if (c == 123 && !inQuotation) {
                ++bracketCount;
                if (bracketCount > 1) {
                    valueArray[currentIndex++] = c;
                }
            }
            else if (c == 125 && !inQuotation) {
                --bracketCount;

                if (bracketCount == 0) {
                    valueArray[currentIndex++] = 0;
                    onValue = false;
                    currentIndex = 0;
                    returnMap[String(keyArray)].emplace_back(valueArray);
                }
                else {
                    valueArray[currentIndex++] = c;
                }
            }
            else if (c == 32 && !inQuotation && bracketCount == 0) {
                valueArray[currentIndex++] = 0;
                onValue = false;
                currentIndex = 0;
                returnMap[String(keyArray)].emplace_back(valueArray);
            }
            else {
                valueArray[currentIndex++] = c;
            }
        }
    }

    if (currentIndex > 0) {
        valueArray[currentIndex++] = 0;
        returnMap[String(keyArray)].emplace_back(valueArray);
    }

    delete[] keyArray;
    delete[] valueArray;
    return returnMap;
}

Vector<String> ParseStringAsStringArray(const String& stringIn, Boolean ignoreQuotations) {
    Vector<String> returnVector;
    SizeT stringLength = stringIn.size();

    Char* currentStringArray = new Char[stringLength + 2];
    SizeT currentStringSize = 0;
    Boolean inQuotations = false;

    SizeT entriesCount = 1;

    for (Char c : stringIn) { if (CharIsWhitespace(c)) { ++entriesCount; } }
    returnVector.reserve(entriesCount);

    for (Char c : stringIn) {
        if (c == '\"' && !ignoreQuotations) {
            inQuotations = !inQuotations;
        }
        else if (!CharIsWhitespace(c) || inQuotations == true) {
            currentStringArray[currentStringSize++] = c;
        }
        else if (CharIsWhitespace(c) && inQuotations == false) {
            currentStringArray[currentStringSize++] = 0;
            currentStringSize = 0;
            returnVector.emplace_back(currentStringArray);
        }
    }

    if (currentStringSize > 0) {
        currentStringArray[currentStringSize++] = 0;
        returnVector.emplace_back(currentStringArray);
    }
    delete[] currentStringArray;
    return returnVector;
}

Vector<SignedInteger64> ParseStringAsSignedInteger64Array(const String& stringIn, Boolean ignoreQuotations) {
    Vector<SignedInteger64> returnVector;
    SizeT stringLength = stringIn.size();

    Char* currentStringArray = new Char[stringLength + 2];
    SizeT currentStringSize = 0;
    Boolean inQuotations = false;

    String currentNumber;

    SizeT entriesCount = 1;

    for (Char c : stringIn) { if (CharIsWhitespace(c)) { ++entriesCount; } }
    returnVector.reserve(entriesCount);

    for (Char c : stringIn) {
        if (c == '\"' && !ignoreQuotations) {
            inQuotations = !inQuotations;
        }
        else if (!CharIsWhitespace(c) || inQuotations == true) {
            currentStringArray[currentStringSize++] = c;
        }
        else if (CharIsWhitespace(c) && inQuotations == false) {
            currentStringArray[currentStringSize++] = 0;
            currentStringSize = 0;
            currentNumber = String(currentStringArray);
            if (StringCanBecomeInteger(currentNumber)) { returnVector.push_back(std::stoll(currentNumber)); }
        }
    }

    if (currentStringSize > 0) {
        currentStringArray[currentStringSize++] = 0;
        currentNumber = String(currentStringArray);
        if (StringCanBecomeInteger(currentNumber)) { returnVector.push_back(std::stoll(currentNumber)); }
    }
    delete[] currentStringArray;
    return returnVector;
}

Vector<Float64> ParseStringAsFloat64Array(const String& stringIn, Boolean ignoreQuotations) {
    Vector<Float64> returnVector;
    SizeT stringLength = stringIn.size();

    Char* currentStringArray = new Char[stringLength + 2];
    SizeT currentStringSize = 0;
    Boolean inQuotations = false;

    String currentNumber;

    SizeT entriesCount = 1;

    for (Char c : stringIn) { if (CharIsWhitespace(c)) { ++entriesCount; } }
    returnVector.reserve(entriesCount);

    for (Char c : stringIn) {
        if (c == '\"' && !ignoreQuotations) {
            inQuotations = !inQuotations;
        }
        else if (!CharIsWhitespace(c) || inQuotations == true) {
            currentStringArray[currentStringSize++] = c;
        }
        else if (CharIsWhitespace(c) && inQuotations == false) {
            currentStringArray[currentStringSize++] = 0;
            currentStringSize = 0;
            currentNumber = String(currentStringArray);
            if (StringCanBecomeFloat(currentNumber)) { returnVector.push_back(std::stod(currentNumber)); }
        }
    }

    if (currentStringSize > 0) {
        currentStringArray[currentStringSize++] = 0;
        currentNumber = String(currentStringArray);
        if (StringCanBecomeFloat(currentNumber)) { returnVector.push_back(std::stod(currentNumber)); }
    }
    delete[] currentStringArray;
    return returnVector;
}

Vector<UnsignedInteger16> ParseStringAsUnsignedInteger16Array(const String& stringIn, Boolean ignoreQuotations) {
    Vector<UnsignedInteger16> returnVector;
    SizeT stringLength = stringIn.size();

    Char* currentStringArray = new Char[stringLength + 2];
    SizeT currentStringSize = 0;
    Boolean inQuotations = false;

    String currentNumber;

    SizeT entriesCount = 1;

    for (Char c : stringIn) { if (CharIsWhitespace(c)) { ++entriesCount; } }
    returnVector.reserve(entriesCount);

    for (Char c : stringIn) {
        if (c == '\"' && !ignoreQuotations) {
            inQuotations = !inQuotations;
        }
        else if (!CharIsWhitespace(c) || inQuotations == true) {
            currentStringArray[currentStringSize++] = c;
        }
        else if (CharIsWhitespace(c) && inQuotations == false) {
            currentStringArray[currentStringSize++] = 0;
            currentStringSize = 0;
            currentNumber = String(currentStringArray);
            if (StringCanBecomeInteger(currentNumber)) { returnVector.push_back(std::stoi(currentNumber)); }
        }
    }

    if (currentStringSize > 0) {
        currentStringArray[currentStringSize++] = 0;
        currentNumber = String(currentStringArray);
        if (StringCanBecomeInteger(currentNumber)) { returnVector.push_back(std::stoi(currentNumber)); }
    }
    delete[] currentStringArray;
    return returnVector;
}

Boolean GetBoolFromYesNoDefaultNo(const String& str) {
    String str_lower = ToLower(str);
    if (str_lower == "yes") return true;
    //else if (str != "no") FatalError("String " + str + " must be \"yes\" or \"no\"");

    return false;
}

Boolean IsValidTag(const String& tag) {
    if (tag.size() != 3) { return false; }
    if (!CharIsCapital(tag[0]) || !CharIsCapitalOrNumber(tag[1]) || !CharIsCapitalOrNumber(tag[2])) { return false; }

    //TAG is allowed?
    //if (tag == "NOT" || tag == "AND" || tag == "TAG" || tag == "OOB" || tag == "LOG" || tag == "NUM" || tag == "RED") { return false; }
    if (tag == "NOT" || tag == "AND" || tag == "OOB" || tag == "LOG" || tag == "NUM" || tag == "RED") { return false; }

    return true;
}

Boolean EndsWith(const String& str, const String& suffix) {
    if (suffix.size() > str.size()) return false;
    return str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}
Boolean StartsWith(const String& str, const String& prefix) {
    if (prefix.size() > str.size()) return false;
    return str.compare(0, prefix.size(), prefix) == 0;
}

String rSplitHead(const String& str, const String& sep) {
    size_t pos = str.rfind(sep);
    if (pos == String::npos) return str;
    return str.substr(0, pos);
}

void PrintProgressBar(
    SignedInteger32 iteration,
    SignedInteger32 total,
    const String& prefix,
    String suffix,
    SignedInteger32 decimals,
    SignedInteger32 length)
{
    // Calculate percentage
    Float64 percent = 100.0 * iteration / total;

    // Format percent to `decimals` decimal places
    std::ostringstream percentStream;
    percentStream << std::fixed << std::setprecision(decimals) << percent;

    // Build the bar
    int filledLength = length * iteration / total;
    String bar;
    for (int i = 0; i < filledLength; i++)  bar += "█";
    for (int i = filledLength; i < length; i++) bar += "-";

    // Print — \r moves cursor to start of line to overwrite in place
    std::cout << "\r" << prefix << " |" << bar << "| "
              << percentStream.str() << "% " << suffix
              << "\r" << std::flush;

    // New line when complete
    if (iteration == total)
        std::cout << "\n";
}

#ifdef _WIN32
void ForceRemoveAll(const Path& dir) {
    std::error_code ec;

    if (!std::filesystem::exists(dir, ec)) return;

    // Use Windows API to clear FILE_ATTRIBUTE_READONLY on every entry
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir, ec)) {
        DWORD attrs = GetFileAttributesW(entry.path().wstring().c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)) {
            SetFileAttributesW(entry.path().wstring().c_str(),
                               attrs & ~FILE_ATTRIBUTE_READONLY);
        }
    }

    // Also clear on the directory itself
    DWORD attrs = GetFileAttributesW(dir.wstring().c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY))
        SetFileAttributesW(dir.wstring().c_str(), attrs & ~FILE_ATTRIBUTE_READONLY);

    std::filesystem::remove_all(dir, ec);
    if (ec) {
        std::cerr << "Failed to remove " << dir << ": " << ec.message() << "\n";
	}
}

void ForceRemoveFile(const Path& dir) {
    std::error_code ec;

    if (!std::filesystem::exists(dir, ec)) return;

	DWORD attrs = GetFileAttributesW(dir.wstring().c_str());
	if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)) {
		SetFileAttributesW(dir.wstring().c_str(),
						   attrs & ~FILE_ATTRIBUTE_READONLY);
	}

    std::filesystem::remove(dir, ec);
    if (ec) {
        std::cerr << "Failed to remove " << dir << ": " << ec.message() << "\n";
	}
}
#else
void ForceRemoveAll(const Path& dir) {
    std::error_code ec;

    if (!std::filesystem::exists(dir, ec)) return;

    // Use POSIX chmod to clear read-only (S_IWUSR) on every entry
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir, ec)) {
        struct stat st;
        if (stat(entry.path().c_str(), &st) == 0) {
            if (!(st.st_mode & S_IWUSR)) {
                chmod(entry.path().c_str(), st.st_mode | S_IWUSR);
            }
        }
    }

    // Also clear on the directory itself
    struct stat st;
    if (stat(dir.c_str(), &st) == 0) {
        if (!(st.st_mode & S_IWUSR)) {
            chmod(dir.c_str(), st.st_mode | S_IWUSR);
        }
    }

    std::filesystem::remove_all(dir, ec);
    if (ec) {
        std::cerr << "Failed to remove " << dir << ": " << ec.message() << "\n";
    }
}

void ForceRemoveFile(const Path& path) {
    std::error_code ec;

    if (!std::filesystem::exists(path, ec)) return;

    struct stat st;
    if (stat(path.c_str(), &st) == 0) {
        if (!(st.st_mode & S_IWUSR)) {
            chmod(path.c_str(), st.st_mode | S_IWUSR);
        }
    }

    std::filesystem::remove(path, ec);
    if (ec) {
        std::cerr << "Failed to remove " << path << ": " << ec.message() << "\n";
    }
}
#endif