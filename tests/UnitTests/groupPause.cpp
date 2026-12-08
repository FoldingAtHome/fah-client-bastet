// Drives FAH::Client::Group::unitComplete() with work units that failed
// after being downloaded and reports the group's observable state to
// stdout for the test harness to diff.  The log is sent to the screen so
// the harness can also check that the automatic pause gets reported.

#include <fah/client/App.h>
#include <fah/client/Config.h>
#include <fah/client/Group.h>

#include <cbang/ApplicationMain.h>
#include <cbang/SmartPointer.h>

#include <iostream>


namespace FAH {
  namespace Client {
    class GroupPauseTest : public App {
    public:
      void run() override {
        setup();

        cb::SmartPointer<Group> group = new Group(*this, "test");

        // New groups start paused; fold like the web control does.
        group->getConfig().setPaused(false);

        for (unsigned i = 1; i <= 6; i++) {
          group->unitComplete("failed", true);
          std::cout << "unit="       << i
                    << " failed_wus=" << group->getU32("failed_wus", 0)
                    << " lost_wus="   << group->getU32("lost_wus",   0)
                    << " paused="     << group->getConfig().getPaused()
                    << " failed=\""   << group->getString("failed", "")
                    << "\"\n";
        }
      }
    };
  }
}


int main(int argc, char *argv[]) {
  return cb::doApplication<FAH::Client::GroupPauseTest>(argc, argv);
}
