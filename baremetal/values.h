/*
 * values.h compatibility shim for baremetal builds
 *
 * This header is deprecated but DOOM uses MAXINT from it.
 * We provide the definitions via limits.h instead.
 */

#ifndef __BAREMETAL_VALUES_H__
#define __BAREMETAL_VALUES_H__

#include <limits.h>

#ifndef MAXINT
#define MAXINT INT_MAX
#endif

#ifndef MININT
#define MININT INT_MIN
#endif

#ifndef MAXSHORT
#define MAXSHORT SHRT_MAX
#endif

#ifndef MAXLONG
#define MAXLONG LONG_MAX
#endif

#ifndef MAXFLOAT
#define MAXFLOAT 3.40282347e+38F
#endif

#ifndef MAXDOUBLE
#define MAXDOUBLE 1.7976931348623157E+308
#endif

#endif /* __BAREMETAL_VALUES_H__ */
