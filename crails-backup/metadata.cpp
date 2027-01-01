#include "metadata.hpp"
#include <fstream>
#include <iostream>

using namespace std;

Metadata read_metadata(istream& stream)
{
  Metadata results;
  string line_symbol;
  string line_path;

  while (getline(stream, line_symbol) && getline(stream, line_path))
    results.emplace(line_symbol, line_path);
  return results;
}

Metadata read_metadata(const filesystem::path& metadata_path)
{
  ifstream stream(metadata_path);

  if (stream.is_open())
    return read_metadata(stream);
  cerr << "failed to open " << metadata_path << endl;
  return Metadata();
}
