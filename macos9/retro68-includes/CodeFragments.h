/*
 * CodeFragments.h -- Multiversal Interfaces wrapper for the Retro68 build.
 *
 * Retro68's Multiversal Interfaces declare these calls in Multiverse.h rather
 * than in a CodeFragments.h, so this header supplies the standard name.
 */
#if __has_include(<Multiverse.h>)
#include <Multiverse.h>
#else
#include_next <CodeFragments.h>
#endif
