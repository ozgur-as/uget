; uGet Windows installer (NSIS)
;
; Not built directly -- packaging/windows/make-dist.sh assembles the staging
; tree and invokes makensis with the defines below:
;
;   VERSION    version string, e.g. "2.3.0"
;   STAGEDIR   directory whose contents become $INSTDIR (bin/, share/, lib/)
;   UNINSTALL_LIST  generated macros RemoveFiles and RemoveDirs
;   OUTFILE    installer path to write
;   LICENSE    license text shown on the license page
;   ICON       application icon

; 64-bit Unicode installer
Target amd64-unicode
SetCompressor /SOLID lzma

!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"
!include "${UNINSTALL_LIST}"

!define APPNAME    "uGet"
!define PUBLISHER  "uGet Project"
!define EXENAME    "uget-gtk.exe"
!define UNINSTKEY  "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APPNAME}"

Name "${APPNAME} ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\${APPNAME}"
; Reuse the previous location when upgrading.
InstallDirRegKey HKLM "Software\${APPNAME}" "InstallDir"
RequestExecutionLevel admin

VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName"     "${APPNAME}"
VIAddVersionKey "FileDescription" "uGet Download Manager Installer"
VIAddVersionKey "FileVersion"     "${VERSION}"
VIAddVersionKey "ProductVersion"  "${VERSION}"
VIAddVersionKey "LegalCopyright"  "GNU LGPL-2.1-or-later"

!define MUI_ICON   "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_WELCOMEFINISHPAGE_BITMAP "uget-setup.bmp"
!define MUI_ABORTWARNING

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${LICENSE}"
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE CheckFolder
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

!define MUI_FINISHPAGE_RUN "$INSTDIR\bin\${EXENAME}"
!define MUI_FINISHPAGE_RUN_TEXT "Run ${APPNAME}"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; ---------------------------------------------------------------------------

; Windows does not allow writing to the file of a running program.
!macro CheckRunning DIR
	${If} ${FileExists} "${DIR}\bin\${EXENAME}"
		${Do}
			ClearErrors
			FileOpen $0 "${DIR}\bin\${EXENAME}" a
			${IfNot} ${Errors}
				FileClose $0
				${ExitDo}
			${EndIf}
			MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "${APPNAME} is running. Quit it and try again." /SD IDCANCEL IDRETRY +3
			SetErrorLevel 2
			Abort
		${Loop}
	${EndIf}
!macroend

Function .onInit
	SetShellVarContext all
FunctionEnd

; Do not mix our files with other ones, except when upgrading.
Function CheckFolder
	${DirState} "$INSTDIR" $0
	${If} $0 == 1
		${If} ${FileExists} "$INSTDIR\uninstall.exe"
		${AndIf} ${FileExists} "$INSTDIR\bin\${EXENAME}"
			Return
		${EndIf}
		MessageBox MB_OK|MB_ICONEXCLAMATION "This folder is not empty:$\n$INSTDIR$\n$\nSelect an empty or a new folder." /SD IDOK
		${If} ${Silent}
			SetErrorLevel 2
		${EndIf}
		Abort
	${EndIf}
FunctionEnd

Section "${APPNAME}" SecMain
	SectionIn RO

	; silent installation has no directory page
	Call CheckFolder

	; Remove the previous version, including files this one no longer has.
	ReadRegStr $R0 HKLM "Software\${APPNAME}" "InstallDir"
	${If} $R0 != ""
	${AndIf} ${FileExists} "$R0\uninstall.exe"
		!insertmacro CheckRunning $R0
		ExecWait '"$R0\uninstall.exe" /S _?=$R0' $0
		${If} $0 != 0
			MessageBox MB_OK|MB_ICONSTOP "The previous version could not be removed." /SD IDOK
			SetErrorLevel 2
			Abort
		${EndIf}
		Delete "$R0\uninstall.exe"
		RMDir "$R0"
	${EndIf}

	!insertmacro CheckRunning $INSTDIR
	SetOutPath "$INSTDIR"
	File /r "${STAGEDIR}\*.*"

	; An installed copy stores its config in the user profile. The portable
	; zip ships a "uget-portable-mode" marker instead; never create it here.
	Delete "$INSTDIR\bin\uget-portable-mode"

	CreateDirectory "$SMPROGRAMS\${APPNAME}"
	CreateShortCut "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk" "$INSTDIR\bin\${EXENAME}"
	CreateShortCut "$DESKTOP\${APPNAME}.lnk" "$INSTDIR\bin\${EXENAME}"

	WriteRegStr HKLM "Software\${APPNAME}" "InstallDir" "$INSTDIR"

	; Add/Remove Programs
	WriteRegStr HKLM "${UNINSTKEY}" "DisplayName"     "${APPNAME} Download Manager"
	WriteRegStr HKLM "${UNINSTKEY}" "DisplayVersion"  "${VERSION}"
	WriteRegStr HKLM "${UNINSTKEY}" "Publisher"       "${PUBLISHER}"
	WriteRegStr HKLM "${UNINSTKEY}" "DisplayIcon"     "$INSTDIR\bin\${EXENAME}"
	WriteRegStr HKLM "${UNINSTKEY}" "UninstallString" "$INSTDIR\uninstall.exe"
	WriteRegStr HKLM "${UNINSTKEY}" "InstallLocation" "$INSTDIR"
	WriteRegDWORD HKLM "${UNINSTKEY}" "NoModify" 1
	WriteRegDWORD HKLM "${UNINSTKEY}" "NoRepair" 1

	${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
	IntFmt $0 "0x%08X" $0
	WriteRegDWORD HKLM "${UNINSTKEY}" "EstimatedSize" "$0"

	WriteUninstaller "$INSTDIR\uninstall.exe"
SectionEnd

; ---------------------------------------------------------------------------

Function un.onInit
	SetShellVarContext all
FunctionEnd

Section "Uninstall"
	!insertmacro CheckRunning $INSTDIR
	ClearErrors
	!insertmacro RemoveFiles
	${If} ${Errors}
		MessageBox MB_OK|MB_ICONSTOP "Some files could not be removed. Close all programs that use them and try again." /SD IDOK
		SetErrorLevel 2
		Abort
	${EndIf}
	!insertmacro RemoveDirs

	Delete "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk"
	RMDir  "$SMPROGRAMS\${APPNAME}"
	Delete "$DESKTOP\${APPNAME}.lnk"

	Delete "$INSTDIR\uninstall.exe"
	; Only if nothing the user added is left behind.
	RMDir "$INSTDIR"

	DeleteRegKey HKLM "${UNINSTKEY}"
	DeleteRegKey HKLM "Software\${APPNAME}"
SectionEnd
