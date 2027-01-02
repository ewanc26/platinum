/*
 * The PowerPC application's memory partition, replacing the 1 MB 'SIZE' (-1) in
 * Retro68's application template; every flag is the template's. The evidence
 * for the two numbers is in docs/adr/0014-application-partition.md.
 */
#include "Processes.r"

resource 'SIZE' (-1) {
    reserved,
    ignoreSuspendResumeEvents,
    reserved,
    cannotBackground,
    needsActivateOnFGSwitch,
    backgroundAndForeground,
    dontGetFrontClicks,
    ignoreChildDiedEvents,
    is32BitCompatible,
    notHighLevelEventAware,
    onlyLocalHLEvents,
    notStationeryAware,
    dontUseTextEditServices,
    reserved,
    reserved,
    reserved,
    3072 * 1024,   /* preferred */
    2816 * 1024    /* minimum */
};
