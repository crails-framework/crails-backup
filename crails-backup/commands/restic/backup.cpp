#include "backup.hpp"
#include "../../backup/restic.hpp"
#include <crails/database_url.hpp>
#include <crails/logger.hpp>

using namespace std;
using namespace Crails;
using namespace Restic;

string filename_for_database(const Crails::DatabaseUrl& database);
void wipe_expired_backups(BackupBase& backup);

// Files are not copied to a temporary folder: restic reads them where they are,
// which preserves their metadata and only reads again those which changed.
bool BackupCommand::pack_path(const string_view key, const filesystem::path& path)
{
  if (filesystem::exists(path))
  {
    const filesystem::path absolute_path = filesystem::canonical(path);
    const string prefix = filesystem::is_directory(absolute_path) ? "directory." : "file.";

    name_to_path_map.emplace(prefix + string(key), absolute_path.string());
    sources.push_back(absolute_path.string());
  }
  else
    logger << "crails-backup could not solve " << path.string() << Logger::endl;
  return true;
}

bool BackupCommand::pack_database(const string& url)
{
  if (BackupCommandBase::pack_database(url))
  {
    sources.push_back((tmp_dir / filename_for_database(Crails::DatabaseUrl(url.c_str()))).string());
    return true;
  }
  return false;
}

bool BackupCommand::pack_metadata()
{
  if (BackupCommandBase::pack_metadata())
  {
    sources.push_back((tmp_dir / "crails-backup.data").string());
    return true;
  }
  return false;
}

bool BackupCommand::store_backup()
{
  ResticBackup repository(options["name"].as<string>());
  vector<string> arguments{
    "backup",
    "--tag", ResticBackup::tag,
    "--host", ResticBackup::hostname(),
    // the list of paths may change over time: do not use it to find the parent snapshot
    "--group-by", "host,tags",
    "--"
  };

  arguments.insert(arguments.end(), sources.begin(), sources.end());
  // an incomplete snapshot (exit status 3) is a failure: older backups are kept
  if (repository.initialize_repository() && repository.run(arguments))
  {
    repository.only_this_host();
    wipe_expired_backups(repository);
    return true;
  }
  return false;
}
