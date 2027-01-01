#include "doonos.h"

doonos::Status runExampleRobot(const doonos::RuntimeHooks& runtimeHooks) {
  const doonos::Status status = doonos::configureRuntime(runtimeHooks);
  if (status != doonos::Status::ok) {
    return status;
  }
  return doonos::runBackgroundLoop();
}
