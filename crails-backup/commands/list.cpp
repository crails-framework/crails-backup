#include "list.hpp"
#include "exit_status.hpp"
#include "../backup/base.hpp"
#include <filesystem>
#include <iostream>
#if __cplusplus >= 202002L
# include <format>
#endif

using namespace std;

const char* get_backup_root();
  
void ListCommandBase::options_description(boost::program_options::options_description& desc) const
{
  desc.add_options()
    ("name,n", boost::program_options::value<std::string>(), "backup name")
    ("short,s", "displays backup ids only");
}

int ListCommandBase::run()
{
  return options.count("name")
       ? list_files()
       : list_backups();
}

int ListCommandBase::list_backups()
{
  filesystem::path backup_root = get_backup_root();

  if (filesystem::exists(backup_root))
  {
    for (const auto& entry : filesystem::directory_iterator(backup_root))
    {
      const string name = entry.path().filename().string();

      if (entry.is_directory() && name.front() != '.')
        cout << name << endl;
    }
  }
  return (int)ExitStatus::Success;
}

int ListCommandBase::list_files(const BackupBase& backup)
{
  return print(backup.list());
}

int ListCommandBase::print(const BackupList& archives)
{
  bool short_mode = options.count("short");

  for (const auto& archive : archives)
  {
    if (short_mode)
      cout << archive.first << endl;
    else
    {
#if __cplusplus < 202002L || defined(CHRONO_NO_FORMAT)
      cout << left << setw(20) << archive.first << ' ' << chrono::system_clock::to_time_t(archive.second) << endl;
#else
      cout << left << setw(20) << archive.first << ' ' << format("{:%H:%M %Y-%m-%d}", archive.second) << endl;
#endif
    }
  }
  return (int)ExitStatus::Success;
}
