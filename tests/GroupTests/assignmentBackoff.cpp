// Exercise Group::update synchronously without starting cores or issuing requests.
#include <fah/client/App.h>
#include <fah/client/Config.h>
#include <fah/client/Groups.h>
#include <fah/client/GPUResources.h>
#include <fah/client/Units.h>

#include <cbang/ApplicationMain.h>
#include <cbang/json/Reader.h>

#include <iostream>

using namespace FAH::Client;

namespace {
  struct TestGroup : Group {
    using Group::Group;
    using Group::update;
  };

  struct TestGPUs : GPUResources {
    using GPUResources::GPUResources;
    using GPUResources::load;
  };

  struct TestUnit : Unit {
    using Unit::Unit;
    using Unit::setWait;
    using Unit::setState;
  };

  class AssignmentBackoffTest : public App {
  public:
    void run() override {
      setup();
      auto devices = cb::SmartPtr(new TestGPUs(*this));
      gpus = devices;
      devices->load(*cb::JSON::Reader::parse("[]"));

      auto group = cb::SmartPtr(new TestGroup(*this, "test"));
      getGroups()->insert("test", group);
      auto &config = group->getConfig();
      config.insert("cpus", 1);
      for (const char *id: {"A", "B", "C"}) {
        auto gpu = cb::SmartPtr(new GPUResource(cb::GPUDevice(id)));
        gpu->insertBoolean("supported", true);
        gpu->insert("cuda", cb::JSON::Reader::parse("{}"));
        devices->insert(gpu->getID(), gpu);
        config.get("gpus")->insert(
          gpu->getID(), cb::JSON::Reader::parse(R"({"enabled":true})"));
      }

      // Use only one host thread. GPU C stays free throughout the test.
      auto pending = cb::SmartPtr(new TestUnit(*this, "test", 1, 0, {"gpu:A"}));
      pending->setWait(60);
      auto ready = cb::SmartPtr(new TestUnit(*this, cb::JSON::Reader::parse(
        R"({"state":{"id":"ready","group":"test","number":2,"cpus":1,
                     "gpus":["gpu:B"],"state":"CORE"},"data":{}})")));
      ready->setState(UnitState::UNIT_RUN);
      ready->setPause(true);
      getUnits()->add(pending);
      getUnits()->add(ready);

      config.setPaused(true);
      group->update();
      std::cout << "paused=" << ready->getBoolean("paused") << '\n';

      config.setPaused(false);
      unsigned enabled = 0;
      for (unsigned i = 0; i < 8; i++) {
        group->update();
        if (!ready->isPaused()) enabled++;
      }
      std::cout << "enabled=" << enabled << '\n';

      ready->setGPUs({"gpu:A"});
      group->update();
      std::cout << "gpu conflict=" << ready->isPaused() << '\n';

      ready->setGPUs({"gpu:B"});
      pending->setCPUs(1);
      group->update();
      std::cout << "cpu conflict=" << ready->isPaused() << '\n';
      std::cout << "waiting=" << pending->isWaiting() << '\n';
      std::cout << "units=" << getUnits()->size() << '\n';

      // GPU-only groups can still share a thread when none is reserved.
      pending->setCPUs(0);
      config.insert("cpus", 0);
      group->update();
      std::cout << "gpu only=" << !ready->isPaused() << '\n';
    }
  };
}

int main(int argc, char *argv[]) {
  return cb::doApplication<AssignmentBackoffTest>(argc, argv);
}
