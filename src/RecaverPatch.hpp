#pragma once
namespace remedia {
// Returns true when a recognized ReCaver host was handled (including safe skip).
bool activateRecaver(void* host);
void shutdownRecaver();
}
