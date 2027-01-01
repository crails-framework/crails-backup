#include "wipe.hpp"
#include "../exit_status.hpp"
#include "../../backup/restic.hpp"

using namespace std;
using namespace Restic;

int Restic::WipeCommand::run()
{
  if (options.count("name"))
  {
    const ResticBackup repository(options["name"].as<string>());

    // outside of CRAILS_BACKUP_PATH, restic has to remove the snapshots itself
    if (!repository.uses_default_location())
    {
      vector<ResticSnapshot> snapshots;
      vector<string> ids;

      if (!repository.snapshots(snapshots))
        return (int)ExitStatus::StorageFailed;
      for (const ResticSnapshot& snapshot : snapshots)
        ids.push_back(snapshot.id);
      if (!repository.wipe_many(ids))
        return (int)ExitStatus::StorageFailed;
    }
  }
  return ::WipeCommand::run();
}
