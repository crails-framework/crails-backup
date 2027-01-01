#include <crails/logger.hpp>
#include <crails/read_file.hpp>
#include <crails/cli/command_index.hpp>
#include <crails/cli/process.hpp>
#include <filesystem>
#include <iostream>
#include "logger.hpp"
#include "commands/add.hpp"
#include "commands/tar/backup.hpp"
#include "commands/tar/restore.hpp"
#include "commands/tar/list.hpp"
#include "commands/restic/backup.hpp"
#include "commands/restic/restore.hpp"
#include "commands/restic/list.hpp"
#include "commands/restic/wipe.hpp"
#include "commands/status.hpp"
#include "commands/wipe.hpp"
#include "commands/remove.hpp"

#define MAKE_COMMAND(type, command) return make_shared<type::command##Command>()

#define FIND_COMMAND(command, backend) \
  [backend]() -> shared_ptr<Crails::Command> \
  { \
    if (backend == "tar") \
      MAKE_COMMAND(Tar, command); \
    else if (backend == "restic") \
      MAKE_COMMAND(Restic, command); \
    else \
      throw std::runtime_error("no suitable backup backend found (expected restic or tar" \
        + (backend.empty() ? std::string(")") : ", got `" + backend + "`)")); \
  }

std::filesystem::path exe_path;

using namespace std;

static string find_backend()
{
  const char* result = getenv("CRAILS_BACKUP_BACKEND");

  if (result != nullptr)
    return result;
  if (Crails::which("restic").length())
    return "restic";
  if (Crails::which("tar").length())
    return "tar";
  return "";
}

class IndexCommand : public Crails::CommandIndex
{
public:
  IndexCommand()
  {
    const string backend = find_backend();
    add_command("backup",  FIND_COMMAND(Backup, backend));
    add_command("restore", FIND_COMMAND(Restore, backend));
    add_command("list",    FIND_COMMAND(List, backend));
    add_command("add",     []() { return make_shared<AddCommand>(); });
    add_command("remove",  []() { return make_shared<RemoveCommand>(); });
    add_command("status",  []() { return make_shared<StatusCommand>(); });
    add_command("wipe",    [backend]() { return backend == "restic" ? make_shared<Restic::WipeCommand>() : make_shared<WipeCommand>(); });
  }
};

const char* get_backup_root();

static void find_exe_file(const char* arg0)
{
  error_code error;

  exe_path = filesystem::canonical(arg0, error);
  if (error)
    exe_path = Crails::which(arg0);
  if (!filesystem::exists(exe_path))
    cerr << "could not find executable path from value '" << arg0 << "', tasks related to crontab will fail" << endl;
}

int main(int argc, const char** argv)
{
  LoggingFile logfile_lock(argc, argv);
  IndexCommand index;
  error_code permission_error;

  if (argv[0])
    find_exe_file(argv[0]);
  if (filesystem::create_directories(get_backup_root()))
    filesystem::permissions(get_backup_root(), filesystem::perms::owner_all, permission_error);
  else
    filesystem::permissions(get_backup_root(), filesystem::perms::others_all, filesystem::perm_options::remove, permission_error);
  if (index.initialize(argc, argv))
    return index.run();
  return -1;
}
