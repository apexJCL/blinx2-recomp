/*
 * mod_lockstep.h - CAT_MOD_LOCKSTEP_SAFE, a mod's flag for a netplay
 * session (toolkit mod API v18, XBOX_MOD_LOCKSTEP_SAFE; openspec change
 * coop-p1-lockstep D9): the mod changes guest state only from its settings
 * and guest state, so two machines in a session stay in step with it on.
 * A toolkit before v18 has no flag and no session: 0 there.
 *
 * Include after the toolkit's mod.h.
 */
#ifndef CAT_MOD_LOCKSTEP_H
#define CAT_MOD_LOCKSTEP_H

#ifdef XBOX_MOD_LOCKSTEP_SAFE
#  define CAT_MOD_LOCKSTEP_SAFE XBOX_MOD_LOCKSTEP_SAFE
#else
#  define CAT_MOD_LOCKSTEP_SAFE 0u
#endif

#endif /* CAT_MOD_LOCKSTEP_H */
