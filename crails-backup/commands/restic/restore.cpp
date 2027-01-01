#include "../../database_reference.hpp"
#include "restore.hpp"
#include "../exit_status.hpp"
#include "../../backup/restic.hpp"
#include <crails/cli/process.hpp>
#include <crails/database_url.hpp>
#include <crails/logger.hpp>
#include <cstdlib>
#include <sys/stat.h>

using namespace std;
using namespace Crails;
using namespace Restic;

// restic reads --include values as patterns
static string escape_pattern(const string& name)
{
  string result;

  for (char c : name)
  {
    if (c == '*' || c == '?' || c == '[' || c == ']' || c == '\\')
      result += '\\';
    result += c;
  }
  return result;
}

static bool is_mount_point(const filesystem::path& path)
{
  struct stat info, parent_info;

  return filesystem::is_directory(filesystem::symlink_status(path))
      && stat(path.c_str(), &info) == 0
      && stat(path.parent_path().c_str(), &parent_info) == 0
      && info.st_dev != parent_info.st_dev;
}

static bool is_inside(const filesystem::path& path, const filesystem::path& folder)
{
  const filesystem::path relative = filesystem::weakly_canonical(path)
    .lexically_relative(filesystem::weakly_canonical(folder));

  return !relative.empty() && *relative.begin() != "..";
}

// Restores a file or a directory of the snapshot as `destination/<filename>`.
// Restoring from its parent folder keeps its permissions and modification time.
bool RestoreCommand::extract(const ResticBackup& repository, const ResticSnapshot& snapshot, const filesystem::path& source, const filesystem::path& destination)
{
  return repository.run({
    "restore", snapshot.id + ':' + source.parent_path().string(),
    "--include", '/' + escape_pattern(source.filename().string()),
    "--target", destination.string()
  }) && filesystem::exists(filesystem::symlink_status(destination / source.filename()));
}

bool RestoreCommand::restore_path(const ResticBackup& repository, const ResticSnapshot& snapshot, const filesystem::path& source, const filesystem::path& target)
{
  require_parent_path(target);
  if (repository.uses_default_location() && is_inside(repository.repository(), target))
  {
    logger << Logger::Error << "not restoring " << target.string() << ": it contains the backup repository. Use --file to restore somewhere else." << Logger::endl;
    return false;
  }
  // A mount point cannot be replaced: empty it and restore inside of it
  if (is_mount_point(target))
  {
    ExecutableCommandOutput output;

    // make sure the snapshot can be read before removing anything
    if (!repository.run({"ls", snapshot.id, source.string()}, output))
      return false;
    for (const auto& entry : filesystem::directory_iterator(target))
      filesystem::remove_all(entry.path());
    return repository.run({"restore", snapshot.id + ':' + source.string(), "--target", target.string()});
  }

  // Restore next to the target, then swap: a failure leaves the target untouched
  string staging_template = (target.parent_path() / ".crails-restore-XXXXXX").string();
  bool success = false;

  if (mkdtemp(staging_template.data()) == nullptr)
  {
    logger << Logger::Error << "could not create a temporary folder in " << target.parent_path().string() << Logger::endl;
    return false;
  }
  const filesystem::path staging(staging_template);
  const filesystem::path restored = staging / "new";
  const filesystem::path previous = staging / "previous";
  error_code error;

  if (extract(repository, snapshot, source, restored))
  {
    const bool replacing = filesystem::exists(filesystem::symlink_status(target));

    if (replacing)
      filesystem::rename(target, previous, error);
    if (!error)
    {
      filesystem::rename(restored / source.filename(), target, error);
      if (!error)
        success = true;
      else if (replacing)
      {
        error_code rollback_error;

        filesystem::rename(previous, target, rollback_error);
        if (rollback_error)
        {
          logger << Logger::Error << "could not move " << previous.string() << " back to " << target.string() << Logger::endl;
          return false; // do not remove the staging folder
        }
      }
    }
    if (error)
      logger << Logger::Error << "could not replace " << target.string() << ": " << error.message() << Logger::endl;
  }
  filesystem::remove_all(staging, error);
  return success;
}

bool RestoreCommand::restore_database(const ResticBackup& repository, const ResticSnapshot& snapshot, const string& symbol, const string_view url)
{
  Crails::DatabaseUrl database; database.initialize(url);
  auto function = restore_functions.find(database.type);
  const filesystem::path source = ResticBackup::metadata_path(snapshot).parent_path() / symbol;

  return function != restore_functions.end()
      && extract(repository, snapshot, source, tmp_dir)
      && function->second(database, tmp_dir / symbol);
}

int RestoreCommand::restore(const string_view name, const string& id)
{
  const ResticBackup repository(string(name), id);
  const auto snapshot = repository.find_snapshot(id);

  if (!snapshot)
  {
    logger << Logger::Error << "backup " << id << " not found" << Logger::endl;
    return (int)ExitStatus::SourceNotFound;
  }

  const Metadata metadata = ResticBackup(string(name), snapshot->id).read_metadata();

  if (metadata.empty())
    return (int)ExitStatus::StorageFailed;
  for (const auto& entry : metadata)
  {
    const string& symbol = entry.first;
    const string_view target = resolve_target(entry.first, entry.second);
    bool success = false;

    if (symbol.find("database.") == 0)
      success = restore_database(repository, *snapshot, symbol, target);
    else if (symbol.find("directory.") == 0 || symbol.find("file.") == 0)
    {
      filesystem::path destination = filesystem::absolute(target).lexically_normal();

      if (!destination.has_filename()) // trailing slash
        destination = destination.parent_path();
      success = restore_path(repository, *snapshot, entry.second, destination);
    }
    else
      logger << "backup metadata contains an unknown symbol: " << symbol << Logger::endl;
    if (!success)
    {
      failed = true;
      logger << Logger::Error << "failed to restore " << symbol << Logger::endl;
    }
  }
  return (int)ExitStatus::Success;
}
