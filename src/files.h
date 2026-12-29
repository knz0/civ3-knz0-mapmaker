/* The save folder, and the saves put there. */
#pragma once
#include <cstdint>
#include <string>
#include <vector>

/* the folder meant: the game's own folder and its Conquests folder stand for the Saves folder inside; empty if there is none */
std::string find_saves(const std::string& p);
std::string guess_saves();
/* what may stand in a save's name: the letters the game can show, without the ones Windows keeps for itself */
std::string legal_name(const std::string& t);
/* The save gets this name, with a number if it is taken; own puts it in our folder in the save folder. Returns the name it got, or an error. */
std::string keep_save(const std::string& folder, bool own, const std::string& name, const std::vector<uint8_t>& save, std::string& error);
