version "4.15.1"

// [rc4l] The player class whose fields a HUD reads: secret through players[consoleplayer].mo, so only its own client and those watching it get it; viaLocal through a local, which FUANET narrows the same way; shown to every client.
class NetFieldPlayer : DoomPlayer
{
	int secret;
	int viaLocal;
	int shown;
}

// [rc4l] A marker whose fields of each kind every client's HUD reads.
class NetFieldMarker : Actor
{
	int counter;
	String label;
	double ratio;
	Name tag;
	Array<int> list;
	Actor owner;

	Default
	{
		Radius 8;
		Height 16;
		+NOGRAVITY
	}

	States
	{
	Spawn:
		BAR1 A -1;
		Stop;
	}
}

// [rc4l] Fills every field once player 0 is in, where play code runs alone, so a client holds them only if the snapshot carried them.
class NetFieldHandler : EventHandler
{
	int ticks;
	String phase;
	NetFieldMarker marker;

	override void WorldTick()
	{
		if (ticks >= 70 || !playeringame[0] || !players[0].mo)
		{
			return;
		}
		ticks++;
		if (ticks == 2)
		{
			marker = NetFieldMarker(Actor.Spawn("NetFieldMarker", players[0].mo.pos + (64, 0, 0)));
		}
		if (ticks == 40 && marker)
		{
			marker.counter = 41;
			marker.label = "filled";
			marker.ratio = 0.25;
			marker.tag = 'NetFieldTag';
			marker.list.Push(3);
			marker.list.Push(-9);
			marker.owner = players[0].mo;
			phase = "filled";
		}
		if (ticks == 40)
		{
			for (int i = 0; i < MAXPLAYERS; i++)
			{
				let pawn = NetFieldPlayer(players[i].mo);
				if (playeringame[i] && pawn)
				{
					pawn.secret = 100 + i;
					pawn.viaLocal = 200 + i;
					pawn.shown = 300 + i;
				}
			}
		}
		if (ticks == 41)
		{
			Console.Printf("zstrial filled %s", marker && marker.counter == 41 && phase == "filled" ? "pass" : "fail");
			Console.Printf("zstrial done");
		}
	}

	ui String shownLine;

	// [rc4l] What a HUD would show, which is what makes each field replicate, printed when it changes; a client joining has no pawn yet.
	override void RenderOverlay(RenderEvent e)
	{
		if (NetFieldPlayer(players[consoleplayer].mo) == null || !marker)
		{
			return;
		}
		int mine = NetFieldPlayer(players[consoleplayer].mo).secret;
		let pawn = NetFieldPlayer(players[consoleplayer].mo);
		mine += pawn.viaLocal + pawn.shown;
		String line = String.Format("%d %d %s %.2f %s %d %d %s %d", mine, marker.counter, marker.label, marker.ratio, marker.tag, marker.list.Size(), ticks, phase, marker.owner != null);
		if (line != shownLine)
		{
			shownLine = line;
			Console.Printf("%s", line);
		}
	}
}
