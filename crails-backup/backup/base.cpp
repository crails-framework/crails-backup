#include "base.hpp"
#include <algorithm>
#include <functional>

using namespace std;

filesystem::path get_backup_folder(const string_view name);

BackupBase::BackupBase(const string& name, const string& id)
  : name(name), path(get_backup_folder(name)), id(id)
{
}

bool BackupBase::wipe_many(const vector<string>& ids) const
{
  bool success = true;

  for (const string& backup_id : ids)
  {
    const_cast<BackupBase*>(this)->set_backup_id(backup_id);
    success = wipe() && success;
  }
  return success;
}

static bool compare_backup_list_value(const BackupList::value_type& a, const BackupList::value_type& b)
{
  return a.second < b.second;
}

void BackupSortFunctor::sort(BackupList& list)
{
  std::sort(list.begin(), list.end(), compare_backup_list_value);
}
