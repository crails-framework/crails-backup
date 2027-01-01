#include "restic.hpp"
#include "../hide_passwords.hpp"
#include <crails/cli/process.hpp>
#include <crails/datatree.hpp>
#include <crails/logger.hpp>
#include <cstdlib>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unistd.h>

using namespace std;
using namespace Crails;

const char* get_backup_root();

const char* ResticBackup::tag = "crails-backup";

// restic >= 0.17 exit status for a repository which does not exist
static const int repository_not_found = 10;

static bool has_env(const char* name)
{
  const char* value = getenv(name);

  return value && value[0] != '\0';
}

static bool user_provides_password()
{
  return has_env("RESTIC_PASSWORD")
      || has_env("RESTIC_PASSWORD_FILE")
      || has_env("RESTIC_PASSWORD_COMMAND");
}

static filesystem::path default_password_file()
{
  return filesystem::absolute(get_backup_root()) / ".restic-password";
}

static void require_password_directory(const filesystem::path& path)
{
  error_code error;

  if (filesystem::create_directories(path, error))
    filesystem::permissions(path, filesystem::perms::owner_all, error);
}

static std::string generate_password()
{
  unsigned char bytes[32];
  ifstream random("/dev/urandom", ios::binary);
  ostringstream password;

  if (random.read(reinterpret_cast<char*>(bytes), sizeof(bytes)))
  {
    for (unsigned char byte : bytes)
      password << hex << setw(2) << setfill('0') << static_cast<int>(byte);
    password << '\n';
  }
  return password.str();
}

static bool generate_password_file(const filesystem::path& path)
{
  const string content = generate_password();

  require_password_directory(path.parent_path());
  if (!content.empty())
  {
    const int file = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);

    if (file >= 0)
    {
      const bool written = ::write(file, content.c_str(), content.length())
                           == static_cast<ssize_t>(content.length());
      ::close(file);
      if (!written)
        filesystem::remove(path);
      return written;
    }
  }
  return filesystem::exists(path);
}

static chrono::system_clock::time_point parse_time(const string& source)
{
  // RFC 3339, such as 2027-01-01T06:21:06.773562856+01:00
  tm time = {};
  istringstream stream(source);
  long offset = 0;

  stream >> get_time(&time, "%Y-%m-%dT%H:%M:%S");
  if (stream.peek() == '.')
  {
    stream.get();
    while (isdigit(stream.peek()))
      stream.get();
  }
  if (stream.peek() == '+' || stream.peek() == '-')
  {
    char sign, separator;
    int hours = 0, minutes = 0;

    stream >> sign >> hours >> separator >> minutes;
    offset = (hours * 3600L + minutes * 60L) * (sign == '-' ? -1 : 1);
  }
  return chrono::system_clock::from_time_t(timegm(&time) - offset);
}

ResticBackup::ResticBackup(const string& name, const string& id) : BackupBase(name, id)
{
}

bool ResticBackup::uses_default_location() const
{
  return !has_env("CRAILS_BACKUP_REPOSITORY") && !has_env("CRAILS_BACKUP_SERVERNAME");
}

string ResticBackup::repository() const
{
  if (has_env("CRAILS_BACKUP_REPOSITORY"))
  {
    string base = getenv("CRAILS_BACKUP_REPOSITORY");

    if (base.back() != '/' && base.back() != ':')
      base += '/';
    return base + name;
  }
  if (has_env("CRAILS_BACKUP_SERVERNAME"))
    return string("sftp:") + getenv("CRAILS_BACKUP_SERVERNAME") + ':' + path.string();
  // a subfolder, so that repositories left by the former bup backend remain untouched
  return (path / "restic").string();
}

string ResticBackup::hostname()
{
  char buffer[256] = {0};

  if (has_env("RESTIC_HOST"))
    return getenv("RESTIC_HOST");
  gethostname(buffer, sizeof(buffer) - 1);
  return buffer;
}

bool ResticBackup::run(const vector<string>& arguments, ExecutableCommandOutput& output) const
{
  ExecutableCommand command{"restic", {"--retry-lock", "5m"}};

  command.arguments.insert(command.arguments.end(), arguments.begin(), arguments.end());
  // Passed through the environment: repository urls may contain credentials,
  // and command lines can be read by every user of the server
  command.env["RESTIC_REPOSITORY"] = repository();
  command.env["RESTIC_REPOSITORY_FILE"] = "";
  if (!user_provides_password())
  {
    if (!uses_default_location())
    {
      logger << Logger::Error << "a password is required for this repository: set RESTIC_PASSWORD_FILE, RESTIC_PASSWORD_COMMAND or RESTIC_PASSWORD" << Logger::endl;
      return false;
    }
    if (!filesystem::exists(default_password_file()))
    {
      logger << Logger::Error << "missing password file " << default_password_file().string() << Logger::endl;
      return false;
    }
    command.env["RESTIC_PASSWORD_FILE"] = default_password_file().string();
  }
  return run_command(command, output);
}

bool ResticBackup::run(const vector<string>& arguments) const
{
  ExecutableCommandOutput output;

  logger << "+ " << hide_passwords("restic -r " + repository());
  for (const string& argument : arguments)
    logger << ' ' << argument;
  logger << Logger::endl;
  const bool success = run(arguments, output);

  if (output.out.length())
    logger << hide_passwords(output.out) << Logger::endl;
  if (output.error.length())
    logger << Logger::Error << hide_passwords(output.error) << Logger::endl;
  return success;
}

bool ResticBackup::initialize_repository() const
{
  ExecutableCommandOutput output;

  // A password is only ever generated along with a new repository: a new
  // password could not open an existing one.
  if (uses_default_location() && !user_provides_password()
      && !filesystem::exists(filesystem::path(repository()) / "config"))
  {
    if (!generate_password_file(default_password_file()))
    {
      logger << Logger::Error << "could not create " << default_password_file().string() << Logger::endl;
      return false;
    }
    logger << "encryption password is in " << default_password_file().string()
           << ": keep a copy of it somewhere else, backups cannot be read without it" << Logger::endl;
  }
  if (run({"cat", "config"}, output))
    return true;
  if (output.status == repository_not_found
      || output.error.find("Is there a repository at") != string::npos)
    return run({"init"});
  if (output.error.length())
    logger << Logger::Error << hide_passwords(output.error) << Logger::endl;
  return false;
}

bool ResticBackup::snapshots(vector<ResticSnapshot>& results) const
{
  ExecutableCommandOutput output;
  vector<string> arguments{"snapshots", "--json", "--tag", tag};

  results.clear();
  // nothing was ever backed up here
  if (uses_default_location() && !filesystem::exists(filesystem::path(repository()) / "config"))
    return true;
  if (this_host_only)
    arguments.insert(arguments.end(), {"--host", hostname()});
  if (!run(arguments, output))
  {
    if (output.error.length())
      logger << Logger::Error << hide_passwords(output.error) << Logger::endl;
    return false;
  }
  try
  {
    DataTree document;

    document.from_json(output.out);
    document.as_data().each([&results](Data item) -> bool
    {
      ResticSnapshot snapshot;

      snapshot.id = item["id"].as<string>();
      snapshot.time = parse_time(item["time"].as<string>());
      snapshot.paths = item["paths"].to_vector<string>();
      results.push_back(snapshot);
      return true;
    });
  }
  catch (const std::exception& error)
  {
    logger << Logger::Error << "could not read restic output: " << error.what() << Logger::endl;
    return false;
  }
  sort(results.begin(), results.end(), [](const ResticSnapshot& a, const ResticSnapshot& b)
  {
    return a.time < b.time;
  });
  return true;
}

optional<ResticSnapshot> ResticBackup::find_snapshot(const string& searched) const
{
  vector<ResticSnapshot> results;
  optional<ResticSnapshot> match;

  if (searched.empty() || !snapshots(results))
    return {};
  if (searched == "latest")
    return results.empty() ? match : optional<ResticSnapshot>(results.back());
  for (const ResticSnapshot& snapshot : results)
  {
    if (snapshot.id.rfind(searched, 0) == 0)
    {
      if (match)
      {
        logger << Logger::Error << "backup id " << searched << " is ambiguous" << Logger::endl;
        return {};
      }
      match = snapshot;
    }
  }
  return match;
}

BackupList ResticBackup::list() const
{
  BackupList list;
  vector<ResticSnapshot> results;

  snapshots(results);
  for (const ResticSnapshot& snapshot : results)
    list.push_back({snapshot.short_id(), snapshot.time});
  return list;
}

filesystem::path ResticBackup::metadata_path(const ResticSnapshot& snapshot)
{
  for (const string& entry : snapshot.paths)
  {
    const filesystem::path candidate(entry);

    if (candidate.filename() == "crails-backup.data"
        && candidate.parent_path().filename().string().rfind("backup-", 0) == 0)
      return candidate;
  }
  return {};
}

Metadata ResticBackup::read_metadata() const
{
  const auto snapshot = find_snapshot(id);

  if (snapshot)
  {
    const filesystem::path source = metadata_path(*snapshot);
    ExecutableCommandOutput output;

    if (!source.empty() && run({"dump", snapshot->id, source.string()}, output))
    {
      istringstream stream(output.out);

      return ::read_metadata(stream);
    }
    logger << Logger::Error << "could not read metadata of backup " << id << ' '
           << hide_passwords(output.error) << Logger::endl;
  }
  return Metadata();
}

bool ResticBackup::wipe() const
{
  return wipe_many({id});
}

bool ResticBackup::wipe_many(const vector<string>& ids) const
{
  vector<string> arguments{"forget", "--prune"};

  if (ids.empty()) // without ids, forget would apply to every snapshot
    return true;
  arguments.insert(arguments.end(), ids.begin(), ids.end());
  return run(arguments);
}
