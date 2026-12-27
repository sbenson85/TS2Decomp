// Owned statics of the HTML window's elements (standalone/owned_statics/README.md): the bullets drawn so far. The image's
// starts empty (zeroed) and releases the images at exit (0x98742c, registered at 0xd95201); here they go with the process.
#include "gz/cHTMLDocument.h"

TS2_OWNED_STATIC(std::vector<cHTMLDocument::Bullet>, 10f4f20){};
