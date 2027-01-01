#pragma once
#include "../list.hpp"

namespace Restic
{
  class ListCommand : public ListCommandBase
  {
  public:
    int list_files() override;
  };
}
