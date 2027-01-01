#include "list.hpp"
#include "../exit_status.hpp"
#include "../../backup/restic.hpp"

using namespace std;
using namespace Restic;

int ListCommand::list_files()
{
  const ResticBackup repository(options["name"].as<string>());
  vector<ResticSnapshot> snapshots;
  BackupList list;

  if (!repository.snapshots(snapshots))
    return (int)ExitStatus::StorageFailed;
  for (const ResticSnapshot& snapshot : snapshots)
    list.push_back({snapshot.short_id(), snapshot.time});
  return print(list);
}
