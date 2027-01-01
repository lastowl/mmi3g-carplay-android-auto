/* C11 names the car's headers do not have; forced in with -include */
#ifndef MMI_COMPAT_H
#define MMI_COMPAT_H
#ifndef __ASSEMBLER__
#include <stddef.h>
#define static_assert _Static_assert
typedef union { long long ll; double d; void *p; } mmi_max_align_t;
#define max_align_t mmi_max_align_t
#endif
#endif
