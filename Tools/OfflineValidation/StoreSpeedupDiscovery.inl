 {
 // Reuse the native test's actual paid unlock/research fixture verbatim. The
 // fixture supplies two Academies and a Locker, deliberately no General Store.
 BYMMonsterSpeedupTests::FSettingsGuard Settings;FAutomationTestBase Diagnostics;
 auto JobSave=BYMMonsterSpeedupTests::Fixture(Diagnostics,true,true);EXPECT(JobSave.IsValid());
 FBYMSimulation JobSim;EXPECT(BYMMonsterSpeedupTests::Load(Diagnostics,JobSim,JobSave));
 const FString JobOwner=BYMMonsterSpeedupTests::Owner;
 auto JobRaw=RoundTrip(JobSim.Snapshot(JobOwner,FString()),Baseline,Frames);FStoreMenus JobUI;Refresh(JobUI,Controller,JobRaw);
 EXPECT(!Bool(JobUI.Shop(),TEXT("storeAvailable")));EXPECT(Array(JobUI.Shop(),TEXT("speedups")).Num()==3);
 const auto Unlock=BYMMonsterSpeedupTests::Offer(JobSim,TEXT("unlock"));
 const auto First=BYMMonsterSpeedupTests::Offer(JobSim,TEXT("research"),TEXT("C1"));
 const auto Second=BYMMonsterSpeedupTests::Offer(JobSim,TEXT("research"),TEXT("C2"));
 const FString LockerId=String(Unlock,TEXT("building")),FirstId=String(First,TEXT("building")),SecondId=String(Second,TEXT("building"));
 EXPECT(!LockerId.IsEmpty()&&!FirstId.IsEmpty()&&!SecondId.IsEmpty());EXPECT(FirstId!=SecondId);EXPECT(String(First,TEXT("job"))!=String(Second,TEXT("job")));
 JobUI.ArmyTab=1;JobUI.InspectedMonster=TEXT("C3");EXPECT(JobUI.MonsterWorkSpeedupBuilding()==LockerId);
 JobUI.ArmyTab=2;JobUI.InspectedMonster=TEXT("C1");EXPECT(JobUI.MonsterWorkSpeedupBuilding()==FirstId);
 JobUI.InspectedMonster=TEXT("C2");EXPECT(JobUI.MonsterWorkSpeedupBuilding()==SecondId);
 JobUI.InspectedMonster=TEXT("C99");EXPECT(JobUI.MonsterWorkSpeedupBuilding().IsEmpty());JobUI.ArmyTab=0;JobUI.InspectedMonster=TEXT("C3");EXPECT(JobUI.MonsterWorkSpeedupBuilding().IsEmpty());
 for(const FString& Id:{LockerId,FirstId,SecondId}){
  JobUI.Popup.Empty();JobUI.OpenBuildingSpeedup(Id);EXPECT(JobUI.Popup==TEXT("Store"));EXPECT(JobUI.SpeedupBuilding==Id);EXPECT(JobUI.StoreCategory==2);EXPECT(!JobUI.bStoreOverdrivePage);
 }
 JobUI.Popup.Empty();JobUI.OpenBuildingSpeedup(TEXT("missing"));EXPECT(JobUI.Popup.IsEmpty());JobUI.bIdle=false;JobUI.OpenBuildingSpeedup(FirstId);EXPECT(JobUI.Popup.IsEmpty());JobUI.bIdle=true;
 // Preserve the selected Academy identity and typed quote through UI dispatch.
 const FString JobId=String(Second,TEXT("job")),Kind=String(Second,TEXT("kind")),Code=TEXT("SP2");
 const int32 Revision=Number(Second,TEXT("revision"));const int64 Quote=Number(JobUI.SpeedupOption(SecondId,Code),TEXT("price"));EXPECT(Quote==20);
 EXPECT(JobUI.StoreSpeedupCurrent(SecondId,JobId,Kind,Code,Revision,Quote));
 for(int V=0;V<9;++V){
  Refresh(JobUI,Controller,JobRaw);JobUI.ClearCommand();auto Work=JobUI.SpeedupJob(SecondId),Option=JobUI.SpeedupOption(SecondId,Code);
  if(V==0)Work->SetStringField(TEXT("job"),TEXT("replacement"));if(V==1)Work->SetStringField(TEXT("kind"),TEXT("unlock"));if(V==2)Work->SetNumberField(TEXT("revision"),Revision+1);if(V==3)Option->SetNumberField(TEXT("price"),Quote+1);
  if(V==4)Option->SetBoolField(TEXT("canBuy"),false);if(V==5)JobUI.bIdle=false;if(V==6)Object(JobUI.Snapshot,TEXT("yard"))->SetStringField(TEXT("id"),TEXT("rival"));if(V==7)JobUI.Snapshot->SetObjectField(TEXT("battle"),MakeShared<FJsonObject>());if(V==8)Work->SetStringField(TEXT("building"),TEXT("unrelated"));
  EXPECT(!JobUI.StoreSpeedupCurrent(SecondId,JobId,Kind,Code,Revision,Quote));JobUI.UseStoreSpeedup(SecondId,JobId,Kind,Code,Revision,Quote);EXPECT(JobUI.SentOperation.IsEmpty());JobUI.bIdle=true;
 }
 Refresh(JobUI,Controller,JobRaw);JobUI.UseStoreSpeedup(SecondId,JobId,Kind,Code,Revision,Quote);EXPECT(JobUI.SentOperation==TEXT("shopSpeedup"));EXPECT(HostOperationAllowed(JobUI.SentOperation));
 const FString SpeedupReceipt=JobUI.SentPayload;auto SpeedupRequest=ReadJson(SpeedupReceipt);
 EXPECT(String(SpeedupRequest,TEXT("building"))==SecondId);EXPECT(String(SpeedupRequest,TEXT("job"))==JobId);EXPECT(String(SpeedupRequest,TEXT("kind"))==TEXT("research"));EXPECT(String(SpeedupRequest,TEXT("code"))==Code);EXPECT(Number(SpeedupRequest,TEXT("revision"))==Revision);EXPECT(Number(SpeedupRequest,TEXT("maxPrice"))==20);
 const double OriginalWallet=Shiny(JobRaw);EXPECT(Accepted(JobSim.Execute(JobOwner,JobUI.SentOperation,SpeedupReceipt)));
 JobRaw=RoundTrip(JobSim.Snapshot(JobOwner,FString()),Baseline,Frames);Refresh(JobUI,Controller,JobRaw);
 EXPECT(Shiny(JobRaw)==OriginalWallet-20);EXPECT(Number(JobUI.SpeedupJob(SecondId),TEXT("remaining"))==Number(Second,TEXT("remaining"))-3600);
 EXPECT(Number(JobUI.SpeedupJob(FirstId),TEXT("remaining"))==Number(First,TEXT("remaining")));EXPECT(Number(JobUI.SpeedupJob(LockerId),TEXT("remaining"))==Number(Unlock,TEXT("remaining")));
 EXPECT(!JobUI.StoreSpeedupCurrent(SecondId,JobId,Kind,Code,Revision,Quote));EXPECT(!Accepted(JobSim.Execute(JobOwner,TEXT("shopSpeedup"),SpeedupReceipt)));
 // Locker and Academy are independent even when both expose SP1-SP4.
 const auto CurrentLocker=JobUI.SpeedupJob(LockerId);JobUI.ClearCommand();JobUI.UseStoreSpeedup(LockerId,String(CurrentLocker,TEXT("job")),TEXT("unlock"),TEXT("SP4"),Number(CurrentLocker,TEXT("revision")),Number(JobUI.SpeedupOption(LockerId,TEXT("SP4")),TEXT("price")));
 EXPECT(JobUI.SentOperation==TEXT("shopSpeedup"));EXPECT(String(ReadJson(JobUI.SentPayload),TEXT("kind"))==TEXT("unlock"));EXPECT(Accepted(JobSim.Execute(JobOwner,JobUI.SentOperation,JobUI.SentPayload)));
 JobRaw=RoundTrip(JobSim.Snapshot(JobOwner,FString()),Baseline,Frames);Refresh(JobUI,Controller,JobRaw);EXPECT(!JobUI.SpeedupJob(LockerId));EXPECT(JobUI.SpeedupJob(FirstId).IsValid());EXPECT(JobUI.SpeedupJob(SecondId).IsValid());
 FBYMSimulation JobReload;EXPECT(BYMMonsterSpeedupTests::Load(Diagnostics,JobReload,JobSim.Serialize()));JobRaw=RoundTrip(JobReload.Snapshot(JobOwner,FString()),Baseline,Frames);Refresh(JobUI,Controller,JobRaw);
 EXPECT(!Accepted(JobReload.Execute(JobOwner,TEXT("shopSpeedup"),SpeedupReceipt)));EXPECT(Number(JobUI.SpeedupJob(SecondId),TEXT("remaining"))==Number(Second,TEXT("remaining"))-3600);
 }
