version "4.15.1"

// [rc4l] A key bound to netevent sends ping to where play code runs, whose NetworkProcess answers the sender's player with an interface event; the event command runs ConsoleProcess where it is typed.
class TrialNetEventHandler : EventHandler
{
	override void NetworkProcess(ConsoleEvent e)
	{
		if (e.Name != "ping")
		{
			return;
		}
		bool fine = e.Player >= 0 && e.Args[0] == 7 && e.Args[1] == -2 && e.Args[2] == 0 && e.IsManual;
		Console.Printf("zstrial ping %s", fine ? "pass" : "fail");
		Console.Printf("zstrial done");
		EventHandler.SendInterfaceEvent(e.Player, "pong", e.Args[0] + 1);
	}

	override void InterfaceProcess(ConsoleEvent e)
	{
		if (e.Name == "pong")
		{
			Console.Printf("zstrial pong %s", e.Args[0] == 8 && e.Player == -1 ? "pass" : "fail");
		}
	}

	override void ConsoleProcess(ConsoleEvent e)
	{
		if (e.Name == "local")
		{
			Console.Printf("zstrial console %s", e.IsManual && e.Args[0] == 3 && e.Player == -1 ? "pass" : "fail");
		}
	}
}
