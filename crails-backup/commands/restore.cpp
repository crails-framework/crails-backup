#include "../database_reference.hpp"
#include "restore.hpp"
#include "exit_status.hpp"
#include <crails/cli/with_path.hpp>
#include <filesystem>
#include <cstdlib>
#include <iostream>
#include <fstream>

using namespace std;

bool restore_mysql(const Crails::DatabaseUrl&, const filesystem::path&);
bool restore_postgres(const Crails::DatabaseUrl&, const filesystem::path&);
bool restore_mongodb(const Crails::DatabaseUrl&, const filesystem::path&);

const DatabaseRestoreFunctionMap RestoreCommandBase::restore_functions = {
  {"mysql",    &restore_mysql},
  {"postgres", &restore_postgres},
  {"mongodb",  &restore_mongodb}
};

void RestoreCommandBase::require_parent_path(const filesystem::path& path)
{
  filesystem::path parent_path = path.parent_path();

  if (!filesystem::exists(parent_path))
  {
    filesystem::create_directories(parent_path);
  }
  else if (!filesystem::is_directory(parent_path))
  {
    throw runtime_error("path " + path.string() + " was expected to be a directory, but it isn't.");
  }
}

RestoreCommandBase::~RestoreCommandBase()
{
  if (filesystem::is_directory(tmp_dir))
    filesystem::remove_all(tmp_dir);
}

void RestoreCommandBase::options_description(boost::program_options::options_description& desc) const
{
  desc.add_options()
    ("name,n",     boost::program_options::value<string>(),         "backup name")
    ("id",         boost::program_options::value<string>(),         "backup id")
    ("database,d", boost::program_options::value<vector<string>>()->multitoken(), "restore a database somewhere other than where it was backed up from, as <key>:<database-url> (see crails-backup.data inside the archive)")
    ("file,f",     boost::program_options::value<vector<string>>()->multitoken(), "restore a file or directory somewhere other than where it was backed up from, as <key>:<path>");
}

static void parse_overrides(const boost::program_options::variables_map& options, const char* option, std::map<std::string, std::string>& overrides)
{
  if (!options.count(option))
    return ;
  for (const std::string& entry : options[option].as<std::vector<std::string>>())
  {
    size_t separator = entry.find(':');

    if (separator == std::string::npos)
      std::cerr << "ignoring malformed override (expected <key>:<value>): " << entry << std::endl;
    else
      overrides[entry.substr(0, separator)] = entry.substr(separator + 1);
  }
}

std::string_view RestoreCommandBase::resolve_target(const std::string& key, const std::string_view recorded) const
{
  auto it = overrides.find(key);

  return it != overrides.end() ? string_view(it->second) : recorded;
}

int RestoreCommandBase::run()
{
  if (options.count("name") && options.count("id"))
  {
    const string name = options["name"].as<string>();
    const string id = options["id"].as<string>();

    parse_overrides(options, "database", overrides);
    for (auto& entry : overrides)
      entry.second = resolve_database_url(entry.second);
    parse_overrides(options, "file", overrides);
    tmp_dir = filesystem::temp_directory_path() / ("restore-" + name);
    tmp_src_dir = filesystem::temp_directory_path() / ("backup-" + name);
    filesystem::remove_all(tmp_dir);
    if (!filesystem::create_directory(tmp_dir))
    {
      cerr << "could not create " << tmp_dir << endl;
      return (int)ExitStatus::StorageFailed;
    }
    filesystem::permissions(tmp_dir, filesystem::perms::owner_all);
    const int status = restore(name, id);
    return status == 0 && failed ? (int)ExitStatus::StorageFailed : status;
  }
  else
    cerr << "missing name or id option" << endl;
  return (int)ExitStatus::MissingArguments;
}
