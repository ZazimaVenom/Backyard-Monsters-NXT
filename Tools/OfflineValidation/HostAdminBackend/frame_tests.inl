// Run the production authority ticker with controlled monotonic and wall clocks.
// One bounded rival pump belongs to each host frame even between world steps.
void TestAuthorityFrames()
{
    FFixture F;
    auto& Server = F.Server;
    auto& Sim = *Server.Simulation;
    Server.LastSimulationMonotonic = Server.LastCleanupMonotonic = FixtureMonotonic;
    const double Start = FixtureMonotonic;
    for (int32 Frame = 1; Frame <= 60; ++Frame)
    {
        FixtureMonotonic = Start + Frame / 60.;
        CHECK(Server.TickAuthority(1.f / 60.f));
        CHECK(Sim.PumpCalls == Frame);
        CHECK(Sim.TickCalls == (Frame == 60 ? 1 : 0));
    }
    CHECK(Sim.LastTickTime == FixtureUnix + .125);
    CHECK(Sim.LastElapsed == 1.f);
    CHECK(Sim.InlineRivalTicks == 0);

    Sim.InBattle = true;
    FixtureMonotonic += .025;
    CHECK(Server.TickAuthority(.025f));
    CHECK(Sim.PumpCalls == 61 && Sim.TickCalls == 1);
    FixtureMonotonic += .1;
    CHECK(Server.TickAuthority(.1f));
    CHECK(Sim.PumpCalls == 62 && Sim.TickCalls == 2);
    CHECK(Sim.LastElapsed == .125f);
    CHECK(Sim.InlineRivalTicks == 0);

    // A delayed host callback must not trigger a burst of rival pumps.
    FixtureMonotonic += 12.;
    CHECK(Server.TickAuthority(12.f));
    CHECK(Sim.PumpCalls == 63 && Sim.TickCalls == 3);
    CHECK(Sim.InlineRivalTicks == 0);
    F.World.NetMode = NM_Client;
    CHECK(Server.TickAuthority(1.f));
    CHECK(Sim.PumpCalls == 63 && Sim.TickCalls == 3);
    F.World.NetMode = NM_ListenServer;
    Server.bRunning = false;
    CHECK(!Server.TickAuthority(1.f));
    CHECK(Sim.PumpCalls == 63 && Sim.TickCalls == 3);
}
