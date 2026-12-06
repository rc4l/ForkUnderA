// [Doruk-Aksoy] Q-Zandronum's standalone ACS functions (24100-24106), by their Q-Zandronum names: footing, the network state, a script's unlagged rewind,
// moving sectors by tag, the campaign check and a projectile's lead.

#ifndef ZX_ACSQZANDRONUM_H
#define ZX_ACSQZANDRONUM_H

class AActor;

namespace zx { namespace acsqz {

// [Doruk-Aksoy] CSF_INAIR, CSF_SOLIDGROUND or CSF_SOLIDACTORS for `actor`, the floor counting up to `threshold` (fixed) above it; in the air for no actor.
int CheckSolidFooting(AActor *actor, int threshold);

// [Doruk-Aksoy] NETSTATE_SINGLE, NETSTATE_SINGLE_MULTIPLAYER, NETSTATE_CLIENT or NETSTATE_SERVER.
int GetNetworkState();

// [Doruk-Aksoy] Rewinds the world to what `actor`'s player saw on a server, held until UnlaggedRestore or the end of the script's run; the tics it went back.
int UnlaggedReconcile(AActor *actor);

// [Doruk-Aksoy] Puts back the rewind a script holds, if any.
void UnlaggedRestore();

// [Doruk-Aksoy] 1 when a sector tagged `tag` has a floor or ceiling mover.
int TagActive(int tag);

// [Doruk-Aksoy] 1 in a campaign's map.
int InCampaign();

// [Doruk-Aksoy] Turns `mobj` to meet `targ` with a shot of `speed` (fixed), leading a moving target; returns 0, as Q-Zandronum's does.
int VelIntercept(AActor *mobj, AActor *targ, int speed);

// [Doruk-Aksoy] One DLevelScript::RunScript call, whose end puts back a rewind taken in it.
class ScriptRun
{
public:
	ScriptRun();
	~ScriptRun();

private:
	ScriptRun(const ScriptRun &);
	ScriptRun &operator=(const ScriptRun &);
	int depth;
};

}} // namespace zx::acsqz

#endif // ZX_ACSQZANDRONUM_H
