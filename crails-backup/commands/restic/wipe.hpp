#pragma once
#include "../wipe.hpp"

namespace Restic
{
  class WipeCommand : public ::WipeCommand
  {
  public:
    int run() override;
  };
}
