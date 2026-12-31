#pragma once
#include <regex>
#include <string>

// Database urls are passed around with their password: hide it from the logs
inline std::string hide_passwords(const std::string& text)
{
  static const std::regex url_password(R"((://[^:/@\s"']*:)[^\s"'/]+@)");

  return std::regex_replace(text, url_password, "$1***@");
}
