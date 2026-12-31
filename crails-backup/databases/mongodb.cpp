#include <crails/database_url.hpp>
#include <crails/logger.hpp>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <iostream>

using namespace std;
using namespace Crails;

static filesystem::path write_config(const DatabaseUrl& database, const filesystem::path& archive)
{
  const filesystem::path path = filesystem::absolute(archive).parent_path() / "mongodb.yaml";
  ofstream stream(path);

  filesystem::permissions(path, filesystem::perms::owner_read | filesystem::perms::owner_write);
  stream << "uri: \"" << database.to_string() << "\"\n";
  return path;
}

bool dump_mongodb(const DatabaseUrl& database, const filesystem::path& target)
{
  const filesystem::path config = write_config(database, target);
  ostringstream stream;

  stream
    << "mongodump"
    << " --archive=" << target
    << " --config=" << config;
  logger << "+ " << stream.str() << Logger::endl;
  return system(stream.str().c_str()) == 0;
}

bool restore_mongodb(const DatabaseUrl& database, const filesystem::path& target)
{
  const filesystem::path config = write_config(database, target);
  ostringstream stream;

  stream
    << "mongorestore"
    << " --archive=" << target
    << " --config=" << config
    << " --drop";
  logger << "+ " << stream.str() << Logger::endl;
  return system(stream.str().c_str()) == 0;
}
