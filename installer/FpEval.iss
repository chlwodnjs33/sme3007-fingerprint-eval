; FpEval 설치 파일 스크립트 (Inno Setup 6)
;
; 직접 컴파일하지 말고 build_installer.ps1 을 실행한다. 스크립트가 빌드 → 파일 모으기(stage) → 이 파일 컴파일을 한다.
; stage 폴더 구조:
;   app\        FpEval.exe, FpEvalCli.exe, AlgoHost32/64.exe, Qt 런타임, VC++ 런타임
;   algorithm\  FpAlgo.dll (64-bit, 기본), x86\FpAlgo.dll (같은 알고리즘의 32-bit)
;   testdll\    dummy_*.dll (32-bit 시험용)
;   docs\       사용 안내, 외부 라이브러리 고지, 라이선스 원문

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef StageDir
  #define StageDir "..\build-installer\stage"
#endif
#ifndef OutputDir
  #define OutputDir "..\build-installer"
#endif

#define AppName "FpEval 지문인식 성능 평가"
#define AppPublisher "SME3007 Team Project"
#define AppExe "FpEval.exe"

[Setup]
; AppId 는 바꾸지 않는다 (같은 값이어야 새 버전이 기존 설치를 덮어쓴다)
AppId={{6E0F3B2A-8C4D-4E8B-9F1A-3D5C7B2E9A41}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppCopyright=Copyright (C) 2026 {#AppPublisher}
VersionInfoVersion={#AppVersion}
VersionInfoCompany={#AppPublisher}
VersionInfoDescription={#AppName} 설치
VersionInfoProductName={#AppName}
DefaultDirName={autopf}\FpEval
DefaultGroupName=FpEval
DisableProgramGroupPage=yes
; 관리자 권한이 없어도 "현재 사용자만" 으로 설치할 수 있게 한다 (시연 PC 대비)
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
; GUI 는 64-bit Qt 프로그램이다. 32-bit 알고리즘 DLL은 AlgoHost32.exe 가 실행한다
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
SetupIconFile=..\eval\gui\FpEval.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
OutputDir={#OutputDir}
OutputBaseFilename=FpEval-Setup-{#AppVersion}
CloseApplications=yes

[Languages]
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "전체 설치"
Name: "compact"; Description: "기본 설치 (시험용 DLL 제외)"
Name: "custom"; Description: "사용자 지정"; Flags: iscustom

[Components]
Name: "main"; Description: "평가 프로그램 (FpEval, FpEvalCli, 실행 호스트)"; Types: full compact custom; Flags: fixed
Name: "algorithm"; Description: "우리 팀 지문인식 알고리즘 DLL (FpAlgo.dll, 64-bit + 32-bit)"; Types: full compact custom
Name: "testdll"; Description: "오류 감지 시험용 DLL (일부러 오작동하는 dummy_*.dll 10종)"; Types: full

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#StageDir}\app\*"; DestDir: "{app}"; Components: main; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\docs\사용 안내.txt"; DestDir: "{app}"; Components: main; Flags: ignoreversion isreadme
Source: "{#StageDir}\docs\*"; Excludes: "사용 안내.txt"; DestDir: "{app}"; Components: main; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\algorithm\FpAlgo.dll"; DestDir: "{app}\algorithm"; Components: algorithm; Flags: ignoreversion
Source: "{#StageDir}\algorithm\x86\FpAlgo.dll"; DestDir: "{app}\algorithm\x86"; Components: algorithm; Flags: ignoreversion
Source: "{#StageDir}\examples\*"; DestDir: "{app}\examples"; Components: main; Flags: ignoreversion
Source: "{#StageDir}\testdll\*"; DestDir: "{app}\testdll"; Components: testdll; Flags: ignoreversion

[Icons]
Name: "{group}\FpEval 지문인식 성능 평가"; Filename: "{app}\{#AppExe}"
Name: "{group}\사용 안내"; Filename: "{app}\사용 안내.txt"
Name: "{group}\FpEval 제거"; Filename: "{uninstallexe}"
Name: "{autodesktop}\FpEval"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,FpEval}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; 프로그램 폴더만 정리한다. 문서\FpEval 의 평가 결과는 지우지 않는다
Type: dirifempty; Name: "{app}\algorithm\x86"
Type: dirifempty; Name: "{app}\algorithm"
Type: dirifempty; Name: "{app}\examples"
Type: dirifempty; Name: "{app}\testdll"
Type: dirifempty; Name: "{app}"
