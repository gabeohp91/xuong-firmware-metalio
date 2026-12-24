; Bộ cài Xưởng firmware (Inno Setup 6). Không gọi thẳng: chạy dong_bo_cai.py, script đó gom tệp vào {#Goi} rồi gọi tệp này.
#ifndef Ban
  #error Chạy qua dong_bo_cai.py
#endif
#define Ten "Xưởng firmware"
#define Exe "Xuong firmware.exe"

[Setup]
AppId={{A4C1E6D2-5B7F-4F0E-9D38-6E2B7C95F1A0}
AppName={#Ten}
AppVersion={#Ban}
AppVerName={#Ten} {#Ban}
AppPublisher=Nguyễn Duy Tùng (duytung.vn)
AppPublisherURL=https://duytung.vn
AppSupportURL=https://github.com/gabeohp91/xuong-firmware-metalio
AppCopyright=© 2026 Nguyễn Duy Tùng
VersionInfoVersion={#Ban}
VersionInfoDescription=Bộ cài Xưởng firmware
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Xuong firmware
DisableDirPage=auto
DisableProgramGroupPage=yes
DefaultGroupName={#Ten}
MinVersion=10.0.17763
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
SetupIconFile={#Goi}\icon.ico
UninstallDisplayIcon={app}\{#Exe}
UninstallDisplayName={#Ten} {#Ban}
WizardStyle=modern
InfoBeforeFile={#Goi}\DOC_TRUOC.txt
OutputDir={#Ra}
OutputBaseFilename=XuongFirmware-{#Ban}-setup
Compression=lzma2/max
SolidCompression=yes
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "vi"; MessagesFile: "Vietnamese.isl"

[Tasks]
Name: "desktop"; Description: "Tạo lối tắt trên màn hình nền"; Flags: unchecked

[InstallDelete]
; Cài đè: bản EDT-OS và thẻ mẫu đi kèm của lần trước được thay bằng bộ mới. Dữ liệu của người dùng nằm chỗ khác, không bị đụng.
Type: filesandordirs; Name: "{app}\kem_theo"

[Files]
Source: "{#Goi}\{#Exe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Goi}\GIAY_PHEP.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Goi}\HUONG_DAN.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Goi}\kem_theo\*"; DestDir: "{app}\kem_theo"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#Ten}"; Filename: "{app}\{#Exe}"
Name: "{group}\Hướng dẫn"; Filename: "{app}\HUONG_DAN.txt"
Name: "{userdesktop}\{#Ten}"; Filename: "{app}\{#Exe}"; Tasks: desktop

[Run]
Filename: "{app}\{#Exe}"; Description: "Mở {#Ten}"; Flags: nowait postinstall skipifsilent

[Code]
var Tai: TDownloadWizardPage;

function CoWebView: Boolean;
var v: String;
begin
  Result := (RegQueryStringValue(HKLM32, 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0'))
    or (RegQueryStringValue(HKCU, 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0'));
end;

procedure InitializeWizard;
begin
  Tai := CreateDownloadPage('Tải thành phần còn thiếu', 'Máy này chưa có bộ hiển thị WebView2 của Microsoft, đang tải về.', nil);
end;

{ Máy thiếu WebView2 thì tải bộ cài nhỏ của Microsoft. Không có mạng thì vẫn cài ứng dụng và nói rõ còn thiếu gì. }
function NextButtonClick(Trang: Integer): Boolean;
var Ma: Integer; Duoc: Boolean;
begin
  Result := True;
  if (Trang <> wpReady) or CoWebView then Exit;
  Duoc := False; Tai.Clear; Tai.Add('https://go.microsoft.com/fwlink/p/?LinkId=2124703', 'webview2.exe', ''); Tai.Show;
  try
    try
      Tai.Download; Duoc := Exec(ExpandConstant('{tmp}\webview2.exe'), '/silent /install', '', SW_HIDE, ewWaitUntilTerminated, Ma) and CoWebView;
    except
    end;
  finally
    Tai.Hide;
  end;
  if not Duoc then SuppressibleMsgBox('Chưa cài được WebView2 của Microsoft. Ứng dụng vẫn được cài, nhưng phải có WebView2 mới mở được. Tìm "WebView2 Runtime" trên trang của Microsoft để cài sau.', mbInformation, MB_OK, IDOK);
end;

{ Gỡ ứng dụng thì hỏi riêng về dữ liệu: trong đó có bản sao lưu của máy đọc sách, mất là không lấy lại được. }
procedure CurUninstallStepChanged(Buoc: TUninstallStep);
var D: String;
begin
  D := ExpandConstant('{localappdata}\XuongFirmware');
  if (Buoc = usPostUninstall) and DirExists(D) and not UninstallSilent then
    if MsgBox('Xoá luôn dữ liệu của ứng dụng, gồm cả các BẢN SAO LƯU máy đọc sách?' + #13#10 + D + #13#10#13#10 + 'Chọn Không nếu bạn còn muốn khôi phục máy sau này.', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then DelTree(D, True, True, True);
end;
