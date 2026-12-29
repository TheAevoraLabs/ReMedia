#include <caver/render/Texture.h>
#include <caver/render/Image.h>
static_assert(sizeof(Caver::Image)==(sizeof(void*)==8?32:28),"Image ABI");
int sizes[sizeof(Caver::Texture)+sizeof(Caver::Image)];
