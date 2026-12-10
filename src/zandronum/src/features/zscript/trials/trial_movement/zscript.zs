version "4.15.1"

// [rc4l] A player that jumps once more in the air and dashes where it faces on the first user button, as movement mods write them, at half gravity so its steps press jump again in the air.
class TrialMover : DoomPlayer
{
	int airJumps;
	int dashCooldown;
	int doubleJumps;
	int dashes;
	double highest;

	Default
	{
		Gravity 0.5;
	}

	override void CheckJump()
	{
		if (player.onground)
		{
			airJumps = 0;
			Super.CheckJump();
		}
		else if ((player.cmd.buttons & BT_JUMP) && !(player.oldbuttons & BT_JUMP) && airJumps < 1)
		{
			airJumps++;
			doubleJumps++;
			Vel.Z = JumpZ;
		}
	}

	override void MovePlayer()
	{
		Super.MovePlayer();
		if (dashCooldown > 0)
		{
			dashCooldown--;
		}
		else if ((player.cmd.buttons & BT_USER1) && !(player.oldbuttons & BT_USER1))
		{
			Vel.XY += AngleToVector(Angle, 20);
			dashCooldown = 20;
			dashes++;
		}
		highest = max(highest, Pos.Z - FloorZ);
	}
}

// [rc4l] Where play code runs, says each move happened once the player made it: the air jump took the player above one jump's peak of 64, and the dash came once.
class TrialMoverHandler : EventHandler
{
	bool doubleTold, dashTold, doneTold;

	override void WorldTick()
	{
		let mover = TrialMover(players[0].mo);
		if (!mover)
		{
			return;
		}
		if (!doubleTold && mover.doubleJumps == 1 && mover.highest > 80)
		{
			doubleTold = true;
			Console.Printf("zstrial double pass");
		}
		if (!dashTold && mover.dashes == 1)
		{
			dashTold = true;
			Console.Printf("zstrial dash pass");
		}
		if (doubleTold && dashTold && !doneTold)
		{
			doneTold = true;
			Console.Printf("zstrial done");
		}
	}
}
