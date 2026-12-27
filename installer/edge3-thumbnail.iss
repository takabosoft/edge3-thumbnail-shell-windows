#define MyAppName "Edge3 Thumbnail Provider"
#define MyAppVersion "0.9.5"
#define MyAppPublisher "Takabo Soft"
#define MyAppId "TakaboSoft.Edge3ThumbnailProvider"

[Setup]
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf64}\Takabo Soft\Edge3 Thumbnail Provider
DefaultGroupName={#MyAppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
ShowLanguageDialog=yes
InfoAfterFile=README.txt
OutputBaseFilename=Edge3ThumbnailProviderSetup-{#MyAppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
VersionInfoVersion={#MyAppVersion}
UninstallDisplayIcon={app}\Edge3Thumbnail.dll

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"

[CustomMessages]
en.VCRedistLaunchFailed=Failed to start VC_redist.x64.exe.
ja.VCRedistLaunchFailed=VC_redist.x64.exe の起動に失敗しました。
en.VCRedistInstallFailed=VC++ runtime installation failed (exit code %d).
ja.VCRedistInstallFailed=VC++ ランタイムのインストールに失敗しました (exit code %d)。
en.ExplorerRestartFailed=Failed to restart Explorer.
ja.ExplorerRestartFailed=Explorer の再起動に失敗しました。
en.ShellExWriteFailed=Failed to register ShellEx.
ja.ShellExWriteFailed=ShellEx のレジストリ登録に失敗しました。
en.ClsidWriteFailed=Failed to register CLSID.
ja.ClsidWriteFailed=CLSID のレジストリ登録に失敗しました。
en.InprocWriteFailed=Failed to register InprocServer32.
ja.InprocWriteFailed=InprocServer32 のレジストリ登録に失敗しました。
en.ThreadingModelWriteFailed=Failed to register ThreadingModel.
ja.ThreadingModelWriteFailed=ThreadingModel のレジストリ登録に失敗しました。

[Files]
Source: "..\build\release\Edge3Thumbnail.dll"; DestDir: "{app}"; DestName: "Edge3Thumbnail.dll"; Flags: ignoreversion
Source: "README.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\License"; DestDir: "{app}"; DestName: "LICENSE"; Flags: ignoreversion
Source: "..\THIRD_PARTY_LICENSES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "VC_redist.x64.exe"; Flags: dontcopy

[Registry]
Root: HKLM64; Subkey: "Software\Classes\.edg3"; ValueType: string; ValueName: ""; ValueData: "edg3file"; Flags: uninsdeletekeyifempty
Root: HKLM64; Subkey: "Software\Classes\.edg3"; ValueType: string; ValueName: "PerceivedType"; ValueData: "image"; Flags: uninsdeletevalue

[Code]
function BracedGuid(const GuidText: string): string;
begin
  Result := Chr(123) + GuidText + Chr(125);
end;

function IsVCRuntimeInstalled: Boolean;
var
  Installed: Cardinal;
begin
  Result := False;
  if RegQueryDWordValue(
    HKLM64,
    'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64',
    'Installed',
    Installed
  ) then
    Result := (Installed = 1);
end;

function InstallVCRedist: Boolean;
var
  ResultCode: Integer;
  RedistPath: string;
begin
  Result := True;

  if IsVCRuntimeInstalled then
    Exit;

  ExtractTemporaryFile('VC_redist.x64.exe');
  RedistPath := ExpandConstant('{tmp}\VC_redist.x64.exe');

  if not Exec(
    RedistPath,
    '/install /quiet /norestart',
    '',
    SW_HIDE,
    ewWaitUntilTerminated,
    ResultCode
  ) then
  begin
    MsgBox(ExpandConstant('{cm:VCRedistLaunchFailed}'), mbError, MB_OK);
    Result := False;
    Exit;
  end;

  if (ResultCode <> 0) and (ResultCode <> 3010) and (ResultCode <> 1641) then
  begin
    MsgBox(Format(ExpandConstant('{cm:VCRedistInstallFailed}'), [ResultCode]), mbError, MB_OK);
    Result := False;
    Exit;
  end;

  if not IsVCRuntimeInstalled then
  begin
    Log('VC++ ランタイムはインストール完了後に即時確認できませんでした。続行します。');
  end;
end;

procedure RestartExplorer;
var
  ResultCode: Integer;
begin
  if not Exec(
    ExpandConstant('{sys}\cmd.exe'),
    '/C taskkill /F /IM explorer.exe >nul 2>&1 & start "" explorer.exe',
    '',
    SW_HIDE,
    ewWaitUntilTerminated,
    ResultCode
  ) then
    Log(ExpandConstant('{cm:ExplorerRestartFailed}'));
end;

procedure RegisterThumbnailProviderRegistry;
var
  LegacyShellExKey: string;
  LegacyClsidKey: string;
  ShellExKey: string;
  SystemFileAssociationsShellExKey: string;
  ClsidKey: string;
  InprocKey: string;
begin
  LegacyShellExKey :=
    'Software\Classes\edg3file\ShellEx\' + BracedGuid('e357fccd-a995-4576-b01f-234630154e96') + Chr(125);
  LegacyClsidKey :=
    'Software\Classes\CLSID\' + BracedGuid('B5197785-357B-483E-946C-7DD03D059B2E') + Chr(125);
  ShellExKey :=
    'Software\Classes\edg3file\ShellEx\' + BracedGuid('e357fccd-a995-4576-b01f-234630154e96');
  SystemFileAssociationsShellExKey :=
    'Software\Classes\SystemFileAssociations\.edg3\ShellEx\' + BracedGuid('e357fccd-a995-4576-b01f-234630154e96');
  ClsidKey :=
    'Software\Classes\CLSID\' + BracedGuid('B5197785-357B-483E-946C-7DD03D059B2E');
  InprocKey := ClsidKey + '\InprocServer32';

  RegDeleteKeyIncludingSubkeys(HKLM64, LegacyShellExKey);
  RegDeleteKeyIncludingSubkeys(HKLM64, LegacyClsidKey);

  if not RegWriteStringValue(HKLM64, ShellExKey, '', BracedGuid('B5197785-357B-483E-946C-7DD03D059B2E')) then
    MsgBox(ExpandConstant('{cm:ShellExWriteFailed}'), mbError, MB_OK);

  if not RegWriteStringValue(HKLM64, SystemFileAssociationsShellExKey, '', BracedGuid('B5197785-357B-483E-946C-7DD03D059B2E')) then
    MsgBox(ExpandConstant('{cm:ShellExWriteFailed}'), mbError, MB_OK);

  if not RegWriteStringValue(HKLM64, ClsidKey, '', 'Edg3 Thumbnail Provider') then
    MsgBox(ExpandConstant('{cm:ClsidWriteFailed}'), mbError, MB_OK);

  if not RegWriteStringValue(HKLM64, InprocKey, '', ExpandConstant('{app}\Edge3Thumbnail.dll')) then
    MsgBox(ExpandConstant('{cm:InprocWriteFailed}'), mbError, MB_OK);

  if not RegWriteStringValue(HKLM64, InprocKey, 'ThreadingModel', 'Apartment') then
    MsgBox(ExpandConstant('{cm:ThreadingModelWriteFailed}'), mbError, MB_OK);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  ShellExKey: string;
  SystemFileAssociationsShellExKey: string;
  ClsidKey: string;
begin
  if CurUninstallStep <> usUninstall then
    Exit;

  ShellExKey :=
    'Software\Classes\edg3file\ShellEx\' + BracedGuid('e357fccd-a995-4576-b01f-234630154e96');
  SystemFileAssociationsShellExKey :=
    'Software\Classes\SystemFileAssociations\.edg3\ShellEx\' + BracedGuid('e357fccd-a995-4576-b01f-234630154e96');
  ClsidKey :=
    'Software\Classes\CLSID\' + BracedGuid('B5197785-357B-483E-946C-7DD03D059B2E');

  RegDeleteKeyIncludingSubkeys(HKLM64, ClsidKey + '\InprocServer32');
  RegDeleteKeyIncludingSubkeys(HKLM64, ClsidKey);
  RegDeleteKeyIncludingSubkeys(HKLM64, ShellExKey);
  RegDeleteKeyIncludingSubkeys(HKLM64, SystemFileAssociationsShellExKey);
  RegDeleteKeyIncludingSubkeys(HKLM64, ShellExKey + Chr(125));
  RegDeleteKeyIncludingSubkeys(HKLM64, ClsidKey + Chr(125));
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    RegisterThumbnailProviderRegistry;

  if CurStep = ssDone then
    RestartExplorer;
end;

function InitializeSetup(): Boolean;
begin
  Result := InstallVCRedist;
end;
