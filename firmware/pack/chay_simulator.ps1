<# Dựng rồi mở CrossPoint Simulator cho Metalio E-Ink 4 Plus.
   -An            chạy ẩn, không mở cửa sổ (dùng kèm -KichBan)
   -KichBan "…"   kịch bản chạm/phím, vd "0:WAIT:Entering activity: Home;1500:SHOT:D:/a.bmp;2000:QUIT"
                  Mốc thời gian (ms) cộng dồn từ WAIT gần nhất.
   -The <thư mục> thư mục đóng vai thẻ SD (mặc định 2_process\the_sd)
   -TiLe 0.75     cỡ cửa sổ so với 684x1216 thật
   -KhongDung     bỏ qua bước dựng, chạy bản đã có
   -ChiDung       chỉ dựng, không chạy
   -Cong 8080     cổng web của firmware trên máy tính #>
param([switch]$An,[string]$KichBan,[string]$The,[double]$TiLe=0.75,[switch]$KhongDung,[switch]$ChiDung,[int]$Cong=8080)
$ErrorActionPreference='Stop'
$goc=(Resolve-Path "$PSScriptRoot\..\..").Path
$fw="$goc\.source\crosspoint"; $sim="$goc\.source\crosspoint-simulator"; $moi='simulator_metalio_eink4_plus'
$ucrt='C:\msys64\ucrt64\bin'
if(-not (Test-Path "$ucrt\gcc.exe")){throw "Thiếu MSYS2 UCRT64 ở $ucrt"}
$env:PATH="$ucrt;$env:PATH"; $env:PYTHONUTF8='1'; $env:PLATFORMIO_SETTING_ENABLE_TELEMETRY='no'
if(-not $KhongDung){
  if(-not (Select-String -Quiet -Path "$sim\src\HalDisplay.h" -Pattern 'supportsGray16Image')){
    git -C $sim apply --whitespace=nowarn "$PSScriptRoot\va_simulator.patch"; if($LASTEXITCODE){throw 'Không áp được va_simulator.patch (simulator đã đổi?)'}
  }
  Copy-Item "$PSScriptRoot\platformio.local.ini" "$fw\platformio.local.ini" -Force
  Push-Location $fw; try{ & "$goc\.venv\Scripts\pio.exe" run -e $moi -j 12; $ma=$LASTEXITCODE } finally { Pop-Location }
  if($ma){exit $ma}
}
if($ChiDung){exit 0}
if(-not $The){$The="$goc\2_process\the_sd"}
if(-not (Test-Path "$The\books")){New-Item -ItemType Directory -Force "$The\books"|Out-Null; Copy-Item "$goc\1_input\sach_thu\*.epub" "$The\books"}
$env:CROSSPOINT_SIM_SD=(Resolve-Path $The).Path.Replace('\','/')
$env:CROSSPOINT_SIM_HTTP_PORT="$Cong"; $env:CROSSPOINT_SIM_SCREEN_TEXT='1'
$env:CROSSPOINT_SIM_WINDOW_SCALE=$TiLe.ToString([Globalization.CultureInfo]::InvariantCulture)
if($KichBan){$env:CROSSPOINT_SIM_INPUT_SCRIPT=$KichBan}
if($An){$env:SDL_VIDEODRIVER='dummy'}
Push-Location $fw; try{ & ".pio\build\$moi\program.exe"; $ma=$LASTEXITCODE } finally { Pop-Location }
exit $ma
