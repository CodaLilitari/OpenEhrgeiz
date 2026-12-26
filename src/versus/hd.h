/* Optional local PNG material overrides. See NOTICE. */
#ifndef EHR_VERSUS_HD_H
#define EHR_VERSUS_HD_H

#include "picture.h"

/* Call after loading the costume and before uploading its sheets. A missing
 * directory, unsupported SDL build or bad tile leaves the disc data in use. */
unsigned match_hd(match_body *body, const char *folder);

#endif
