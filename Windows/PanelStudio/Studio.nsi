Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!define APP "GyverPanel Studio"
!define APP_VERSION "1.16.1"
Name "${APP} ${APP_VERSION}"
OutFile "${OUTPUT}"
InstallDir "$LOCALAPPDATA\GyverPanelStudio"
RequestExecutionLevel user
SetCompressor /SOLID lzma
VIProductVersion "1.16.1.0"
VIAddVersionKey "ProductName" "${APP}"
VIAddVersionKey "FileDescription" "GyverPanel Studio Setup"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "CompanyName" "GyverPanelWiFi contributors"
VIAddVersionKey "LegalCopyright" "GyverPanelWiFi contributors"

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_FUNCTION LaunchStudio
!define MUI_FINISHPAGE_RUN_TEXT "Запустить GyverPanel Studio"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Russian"
!insertmacro MUI_LANGUAGE "English"

Function LaunchStudio
  Exec '"$INSTDIR\python\pythonw.exe" "$INSTDIR\studio.py"'
FunctionEnd

Function .onInit
  StrCpy $INSTDIR "$LOCALAPPDATA\GyverPanelStudio"
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Нужна 64-разрядная Windows."
    Abort
  ${EndIf}
FunctionEnd

Section "Studio"
  SetOutPath "$INSTDIR"
  File /r "${PAYLOAD}\*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\GyverPanel Studio"
  CreateShortcut "$SMPROGRAMS\GyverPanel Studio\GyverPanel Studio.lnk" "$INSTDIR\python\pythonw.exe" '"$INSTDIR\studio.py"'
  CreateShortcut "$SMPROGRAMS\GyverPanel Studio\Установить компоненты Arduino.lnk" "$INSTDIR\InstallArduino.cmd"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GyverPanelStudio" "DisplayName" "${APP}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GyverPanelStudio" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GyverPanelStudio" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GyverPanelStudio" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GyverPanelStudio" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GyverPanelStudio" "NoRepair" 1
  DetailPrint "Установка Arduino ESP32 и ESP8266. Требуется интернет."
  ExecWait '"$INSTDIR\python\pythonw.exe" "$INSTDIR\setup_dependencies.py"' $0
  StrCmp $0 0 done
    DetailPrint "Компоненты Arduino можно установить повторно через меню Пуск."
    IfSilent done 0
    MessageBox MB_OK|MB_ICONEXCLAMATION "Компоненты Arduino не установились. Проверьте подключение и повторите установку через меню Пуск. Управление панелью и просмотр готовых BIN доступны."
  done:
SectionEnd

Section "Uninstall"
  SetOutPath "$TEMP"
  Delete "$SMPROGRAMS\GyverPanel Studio\GyverPanel Studio.lnk"
  Delete "$SMPROGRAMS\GyverPanel Studio\Установить компоненты Arduino.lnk"
  RMDir "$SMPROGRAMS\GyverPanel Studio"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\GyverPanelStudio"
  RMDir /r "$LOCALAPPDATA\GyverPanelStudio"
SectionEnd
