#pragma once
#include <fstream>
#include <iostream>
#include <string>

// A database url may be given as `env:<file>`: it is then read from the
// DATABASE_URL line of that file. Command lines can be read by every user of
// the server, and are written in crontabs: this keeps the password out of them.
inline std::string resolve_database_url(const std::string& value)
{
  static const std::string prefix = "env:", variable = "DATABASE_URL=";

  if (value.rfind(prefix, 0) != 0)
    return value;
  std::ifstream file(value.substr(prefix.length()));
  std::string line;

  while (std::getline(file, line))
  {
    if (line.rfind(variable, 0) != 0)
      continue ;
    std::string url = line.substr(variable.length());

    if (url.length() > 1 && (url.front() == '"' || url.front() == '\'') && url.back() == url.front())
      url = url.substr(1, url.length() - 2);
    return url;
  }
  std::cerr << "could not read DATABASE_URL from " << value.substr(prefix.length()) << std::endl;
  return std::string();
}
