#pragma once
#include "data_types.hpp"

//Global throw error function
[[noreturn]] void FATALERROR(const String& msg, const char* file, int line);
#define FatalError(msg) FATALERROR(msg, __FILE__, __LINE__)

//String manipulations
Boolean CharIsCapitalOrNumber(const Char c);
Boolean CharIsCapital(const Char c);
Boolean CharIsLower(const Char c);
Boolean CharIsNumber(const Char c);
Boolean CharIsWhitespace(Char c);
String RemoveQuotes(String str);
String ForwardToBackslashes(String str);
String ToUpper(String str);
String ToLower(String str);
String RemoveStringWhitespace(const String& stringIn);
Boolean StringCanBecomeInteger(const String& str);
Boolean StringCanBecomeFloat(const String& str);

//Return all files of the specified types in a vector
Vector<Path> GetGameFiles(const Path& modDirectory, String folderPath, const Vector<String>& fileTypes, UnsignedInteger16 reserve = 16);
Vector<Path> GetGameFiles(const Path& modDirectory, String folderPath, const String& fileType, UnsignedInteger16 reserve = 16);
Vector<Path> GetGameFiles(const Path& modDirectory, String folderPath, UnsignedInteger16 reserve = 16);

//Get a singluar game file
Path GetGameFile(const Path& modDirectory, String path);

//Loads a file to string, removing all comments and handling @ variables
String LoadFileToString(const String& file);

//Different string parsers for each need
HashMap<String, String> ParseStringForPairsMapUnique(const String& stringIn);
HashMap<String, Vector<String>> ParseStringForPairsMapRepeat(const String& stringIn);

Vector<String> ParseStringAsStringArray(const String& stringIn, Boolean ignoreQuotations = false);
Vector<SignedInteger64> ParseStringAsSignedInteger64Array(const String& stringIn, Boolean ignoreQuotations = false);
Vector<Float64> ParseStringAsFloat64Array(const String& stringIn, Boolean ignoreQuotations = false);
Vector<UnsignedInteger16> ParseStringAsUnsignedInteger16Array(const String& stringIn, Boolean ignoreQuotations = false);

//Returns a boolean from a string "yes" or "no"
Boolean GetBoolFromYesNoDefaultNo(const String& str);

//Checks if a country tag is valid
Boolean IsValidTag(const String& tag);

//Checks the start/end of a string
Boolean EndsWith(const String& str, const String& suffix);
Boolean StartsWith(const String& str, const String& prefix);

//Returns a string up until the last instance of sep
String rSplitHead(const String& str, const String& sep);

void PrintProgressBar(SignedInteger32 iteration, SignedInteger32 total, const String& prefix, String suffix = "Complete", SignedInteger32 decimals = 1, SignedInteger32 length = 100);

void ForceRemoveAll(const Path& dir);
void ForceRemoveFile(const Path& dir);