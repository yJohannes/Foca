; The installer for the GitHub releases (Inno Setup 6). Foca is an MSIX package, so this only trusts
; the certificate of the release and gives the package to Windows, which also handles uninstalling.
; .github/workflows/release.yml passes AppVersion, PackageName and PackageFolder.

#define PackageFile "Foca.Package_" + AppVersion + ".0_x64"

[Setup]
AppName=Foca
AppVersion={#AppVersion}
AppPublisher=yJohannes
AppPublisherURL=https://github.com/yJohannes/Foca
VersionInfoVersion={#AppVersion}
SetupIconFile=..\Foca.Gui\Assets\foca-logo-black-white.ico
OutputBaseFilename=Foca-Setup-{#AppVersion}
MinVersion=10.0.17763
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; For trusting the certificate.
PrivilegesRequired=admin
CreateAppDir=no
Uninstallable=no
WizardStyle=modern
DisableWelcomePage=no
DisableReadyPage=yes
; The packages are already compressed.
Compression=none

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fi"; MessagesFile: "compiler:Languages\Finnish.isl"

[Messages]
en.WelcomeLabel2=This will install [name/ver] on your computer.%n%nFoca dims the windows in the background so you can focus on the one you're using.%n%nSetup also adds the certificate that this release is signed with to the trusted ones on this computer. Windows needs it to install Foca.
fi.WelcomeLabel2=[name/ver] asennetaan tietokoneellesi.%n%nFoca himmentää taustalla olevat ikkunat, jotta voit keskittyä siihen, jota käytät.%n%nAsennus lisää myös tämän julkaisun varmenteen tietokoneen luotettuihin varmenteisiin. Windows tarvitsee sen Focan asentamiseen.

[CustomMessages]
en.Unpacking=Unpacking the files...
fi.Unpacking=Puretaan tiedostoja...
en.Trusting=Adding the certificate...
fi.Trusting=Lisätään varmennetta...
en.Installing=Installing Foca. This can take a minute...
fi.Installing=Asennetaan Focaa. Tämä voi kestää hetken...
en.CertificateFailed=The certificate couldn't be added (error %1).
fi.CertificateFailed=Varmennetta ei voitu lisätä (virhe %1).
en.PackageFailed=Windows couldn't install Foca (error %1).
fi.PackageFailed=Windows ei voinut asentaa Focaa (virhe %1).

[Files]
Source: "Setup.ps1"; Flags: dontcopy
Source: "{#PackageFolder}\{#PackageFile}.msixbundle"; DestName: "Foca.msixbundle"; Flags: dontcopy
Source: "{#PackageFolder}\{#PackageFile}.cer"; DestName: "Foca.cer"; Flags: dontcopy
Source: "{#PackageFolder}\Dependencies\x64\*"; Flags: dontcopy

[Run]
; The letters after the name come from the publisher in Package.appxmanifest.
Filename: "{win}\explorer.exe"; Parameters: "shell:AppsFolder\{#PackageName}_rngs9x2xdrskr!App"; Description: "{cm:LaunchProgram,Foca}"; Flags: postinstall nowait skipifsilent

[Code]
function ErrorCode(Code: Integer): String;
begin
  Result := Format('0x%.8x', [Code]);
end;

function InstallPackage(): Integer;
begin
  // As the user who opened Setup, because a package is installed for one user, and the administrator
  // may be another one.
  if not ExecAsOriginalUser(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
    '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "' + ExpandConstant('{tmp}\Setup.ps1') + '"',
    '', SW_HIDE, ewWaitUntilTerminated, Result) and (Result = 0) then
    Result := 1;
end;

// Installs here instead of in the usual step, because an error returned from here stops Setup and
// is shown to the user.
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Page: TOutputProgressWizardPage;
  Code: Integer;
begin
  Page := CreateOutputProgressPage(SetupMessage(msgWizardInstalling), '');
  Page.Show;
  try
    Page.SetText(CustomMessage('Unpacking'), '');
    Page.SetProgress(1, 4);
    ExtractTemporaryFiles('*');

    Page.SetText(CustomMessage('Trusting'), '');
    Page.SetProgress(2, 4);
    if not Exec(ExpandConstant('{sys}\certutil.exe'), '-f -addstore TrustedPeople "' + ExpandConstant('{tmp}\Foca.cer') + '"',
      '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
    begin
      Result := FmtMessage(CustomMessage('CertificateFailed'), [ErrorCode(Code)]);
      Exit;
    end;

    Page.SetText(CustomMessage('Installing'), '');
    Page.SetProgress(3, 4);
    Code := InstallPackage();
    if Code <> 0 then
      Result := FmtMessage(CustomMessage('PackageFailed'), [ErrorCode(Code)]);
  finally
    Page.Hide;
  end;
end;
