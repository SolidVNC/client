; SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
;
; One installer for all versions of Windows, from Windows 95. It contains
; three builds of the programs, and installs the one that is correct for the
; computer. Refer to build.sh for the parameters.
Unicode false ; An installer with Unicode does not start on Windows 95.
SetCompressor /SOLID lzma
!include MUI2.nsh
!include LogicLib.nsh
!include WinVer.nsh
!include x64.nsh

Name "SolidVNC"
OutFile "${OUTPUT}"
InstallDirRegKey HKLM "Software\SolidVNC" "InstallDir"
RequestExecutionLevel admin
ManifestDPIAware true
ManifestSupportedOS all
BrandingText " "
VIProductVersion "${VERSION}.0"
VIAddVersionKey ProductName "SolidVNC"
VIAddVersionKey FileDescription "SolidVNC installer"
VIAddVersionKey CompanyName "SolidVNC"
VIAddVersionKey LegalCopyright "Copyright (C) 2026 the SolidVNC project owner and contributors"
VIAddVersionKey FileVersion "${VERSION}"
VIAddVersionKey ProductVersion "${VERSION}"

!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\SolidVNC"
!define FILE_TYPE "SolidVNC.Connection"
!define RECORDING_TYPE "SolidVNC.Recording"
!define LINK_TYPE "SolidVNC.Link"

; The signing tool signs the uninstaller while NSIS makes it.
!ifdef SIGN
  !uninstfinalize '${SIGN} "%1"'
!endif

!define MUI_ICON "${SOURCE}/src/gui/res/solidvnc.ico"
!define MUI_UNICON "${SOURCE}/src/gui/res/solidvnc.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${SOURCE}/packaging/windows/welcome.bmp"
!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Start SolidVNC"
!define MUI_FINISHPAGE_RUN_FUNCTION startProgram
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE English

; Tells which build is correct: win95, winxp or win7-x64.
Var build

; Start the connection manager from the last page. The installer has the
; rights of an administrator, and Explorer starts the program without them.
Function startProgram
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\solidvnc-manager.exe"'
FunctionEnd

; Install the programs of one build.
!macro installBuild name
  ${If} $build == "${name}"
    File "${PROGRAMS}/${name}/solidvnc.exe"
    File "${PROGRAMS}/${name}/solidvnc-manager.exe"
    File "${PROGRAMS}/${name}/solidvnc-cli.exe"
  ${EndIf}
!macroend

; Write the command for a link.
;   key  The key below Software\Classes.
!macro writeLinkType key
  WriteRegStr HKLM "Software\Classes\${key}" "" "${LINK_TYPE}"
  WriteRegStr HKLM "Software\Classes\${key}" "URL Protocol" ""
  WriteRegStr HKLM "Software\Classes\${key}\DefaultIcon" "" "$INSTDIR\solidvnc.exe,0"
  WriteRegStr HKLM "Software\Classes\${key}\shell\open\command" "" '"$INSTDIR\solidvnc.exe" --link "%1"'
!macroend

; Open the links of one protocol. If a different program does this now, do not
; change that. On Windows Vista and later, the user can select SolidVNC in the
; settings.
;   protocol  The start of the links, for example vnc.
!macro installLink protocol
  WriteRegStr HKLM "Software\Classes\${LINK_TYPE}\Capabilities\URLAssociations" "${protocol}" "${LINK_TYPE}"
  ReadRegStr $0 HKLM "Software\Classes\${protocol}" ""
  ReadRegStr $1 HKLM "Software\Classes\${protocol}\shell\open\command" ""
  ${If} $0 == "${LINK_TYPE}"
  ${OrIf} $1 == ""
    !insertmacro writeLinkType "${protocol}"
  ${EndIf}
!macroend

; Remove the links of one protocol, if they start SolidVNC.
;   protocol  The start of the links, for example vnc.
!macro uninstallLink protocol
  ReadRegStr $0 HKLM "Software\Classes\${protocol}" ""
  ${If} $0 == "${LINK_TYPE}"
    DeleteRegKey HKLM "Software\Classes\${protocol}"
  ${EndIf}
!macroend

; Open the files of one type with the quick launcher.
;   extension    The end of the file names, for example .svr.
;   type         The name of the type in the registry.
;   description  The name of the type for the user.
!macro installFileType extension type description
  WriteRegStr HKLM "Software\Classes\${extension}" "" "${type}"
  WriteRegStr HKLM "Software\Classes\${type}" "" "${description}"
  WriteRegStr HKLM "Software\Classes\${type}\DefaultIcon" "" "$INSTDIR\solidvnc.exe,0"
  WriteRegStr HKLM "Software\Classes\${type}\shell\open\command" "" '"$INSTDIR\solidvnc.exe" "%1"'
!macroend

; Remove a type of files.
;   extension  The end of the file names, for example .svr.
;   type       The name of the type in the registry.
!macro uninstallFileType extension type
  DeleteRegKey HKLM "Software\Classes\${extension}"
  DeleteRegKey HKLM "Software\Classes\${type}"
!macroend

Section "SolidVNC" main
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  !insertmacro installBuild "win95"
  !insertmacro installBuild "winxp"
  !insertmacro installBuild "win7-x64"
  File /oname=license.txt "${SOURCE}/LICENSE"
  File /oname=copyright.txt "${SOURCE}/COPYRIGHT.md"
  File "${PROGRAMS}/third-party.txt"
  WriteUninstaller "$INSTDIR\uninstall.exe"

  CreateDirectory "$SMPROGRAMS\SolidVNC"
  CreateShortCut "$SMPROGRAMS\SolidVNC\SolidVNC.lnk" "$INSTDIR\solidvnc-manager.exe"
  CreateShortCut "$SMPROGRAMS\SolidVNC\SolidVNC Quick Launcher.lnk" "$INSTDIR\solidvnc.exe"

  ; A double click connects to the computer, or plays the recording.
  !insertmacro installFileType ".solidvnc" "${FILE_TYPE}" "SolidVNC connection"
  !insertmacro installFileType ".svr" "${RECORDING_TYPE}" "SolidVNC recording"

  ; A link connects, after a question.
  !insertmacro writeLinkType "${LINK_TYPE}"
  WriteRegStr HKLM "Software\Classes\${LINK_TYPE}\Capabilities" "ApplicationName" "SolidVNC"
  WriteRegStr HKLM "Software\Classes\${LINK_TYPE}\Capabilities" "ApplicationDescription" \
    "See and control a different computer"
  WriteRegStr HKLM "Software\RegisteredApplications" "SolidVNC" "Software\Classes\${LINK_TYPE}\Capabilities"
  !insertmacro installLink "vnc"
  !insertmacro installLink "ica"
  ${If} $build != "win95"
    !insertmacro installLink "rdp"
  ${EndIf}

  WriteRegStr HKLM "Software\SolidVNC" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "SolidVNC"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\solidvnc.exe"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "Publisher" "SolidVNC"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "URLInfoAbout" "https://solidvnc.github.io"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd

Function .onInit
  ; The library for RDP in the build "winxp" does not start on Windows 2000.
  ${If} ${AtLeastWinXP}
    StrCpy $build "winxp"
  ${Else}
    StrCpy $build "win95"
  ${EndIf}
  ${If} ${RunningX64}
  ${AndIf} ${AtLeastWin7}
    StrCpy $build "win7-x64"
    ; Windows 10 on an ARM processor cannot operate 64-bit Intel programs.
    ${If} ${IsNativeARM64}
    ${AndIfNot} ${AtLeastBuild} 22000
      StrCpy $build "winxp"
    ${EndIf}
  ${EndIf}
  ; NSIS counts all three builds, but installs only one.
  SectionGetSize ${main} $0
  IntOp $0 $0 / 3
  SectionSetSize ${main} $0
  ; Keep a directory from the command line or from an earlier installation.
  ${If} $INSTDIR == ""
    ${If} $build == "win7-x64"
      StrCpy $INSTDIR "$PROGRAMFILES64\SolidVNC"
    ${Else}
      StrCpy $INSTDIR "$PROGRAMFILES\SolidVNC"
    ${EndIf}
  ${EndIf}
FunctionEnd

; Remove the programs. The settings and the saved computers stay.
Section "Uninstall"
  SetShellVarContext all
  Delete "$INSTDIR\solidvnc.exe"
  Delete "$INSTDIR\solidvnc-manager.exe"
  Delete "$INSTDIR\solidvnc-cli.exe"
  Delete "$INSTDIR\license.txt"
  Delete "$INSTDIR\copyright.txt"
  Delete "$INSTDIR\third-party.txt"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\SolidVNC\SolidVNC.lnk"
  Delete "$SMPROGRAMS\SolidVNC\SolidVNC Quick Launcher.lnk"
  RMDir "$SMPROGRAMS\SolidVNC"
  !insertmacro uninstallFileType ".solidvnc" "${FILE_TYPE}"
  !insertmacro uninstallFileType ".svr" "${RECORDING_TYPE}"
  !insertmacro uninstallLink "vnc"
  !insertmacro uninstallLink "ica"
  !insertmacro uninstallLink "rdp"
  DeleteRegValue HKLM "Software\RegisteredApplications" "SolidVNC"
  DeleteRegKey HKLM "Software\Classes\${LINK_TYPE}"
  DeleteRegKey HKLM "Software\SolidVNC"
  DeleteRegKey HKLM "${UNINSTALL_KEY}"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd
