<#
.SYNOPSIS
Copies LogonUI Tweaks settings from their 0.6 names to the names 0.7.0 gave them.

.DESCRIPTION
LogonUI Tweaks 0.7.0 grouped its settings anew, so settings that moved have
new names in Windhawk's storage and start from their defaults. Windhawk keeps
the values stored under the old names, so this copies them to the new names.

Run it as administrator after updating the mod to 0.7.0, then turn the mod
off and on once in Windhawk so that it reads them. It covers a normal Windhawk
install, which keeps settings in the registry, not a portable one. The old
values stay where they are; -WhatIf shows what would be copied. If the mod
was removed before the update, its settings went with it and there is
nothing to copy.
#>
[CmdletBinding(SupportsShouldProcess = $true)]
param(
    # Where Windhawk keeps its mods' settings; another key only for tests.
    [string]$ModsKey = 'HKLM:\SOFTWARE\Windhawk\Engine\Mods'
)
$ErrorActionPreference = 'Stop'

$moved = [ordered]@{
    'volume.keyDisplay'                          = 'keyDisplay.enabled'
    'volume.keyDisplayMedia'                     = 'keyDisplay.media'
    'volume.keyDisplaySlider'                    = 'keyDisplay.slider'
    'volume.keyDisplayText'                      = 'keyDisplay.text'
    'volume.keyDisplayMediaLayout'               = 'keyDisplay.mediaLayout'
    'backButton.showButton'                      = 'signIn.backButton'
    'backButton.showSwitchUser'                  = 'lockScreen.switchUser'
    'lockScreen.idleSeconds'                     = 'signIn.idleSeconds'
    'lockScreen.secondaryMonitors'               = 'signIn.otherMonitors'
    'lockScreen.secondaryMonitorColor'           = 'signIn.otherMonitorsColor'
    'layout.buttonOrder'                         = 'buttons.order'
    'layout.horizontalPosition'                  = 'buttons.position'
    'nativeButtons.showImeMode'                  = 'buttons.windows.imeMode'
    'nativeButtons.showInput'                    = 'buttons.windows.input'
    'nativeButtons.showNetworkSignIn'            = 'buttons.windows.networkSignIn'
    'nativeButtons.showDisconnect'               = 'buttons.windows.disconnect'
    'nativeButtons.showNetwork'                  = 'buttons.windows.network'
    'nativeButtons.showAccessibility'            = 'buttons.windows.accessibility'
    'nativeButtons.showPower'                    = 'buttons.windows.power'
    'nativeButtons.showOther'                    = 'buttons.windows.other'
    'nativeButtons.imeInputSpacing'              = 'buttons.windows.imeInputSpacing'
    'nativeButtons.imeModeVisualOffsetX'         = 'buttons.windows.imeModeOffsetX'
    'percentageLabels.showPercentSign'           = 'buttons.labels.percentSign'
    'percentageLabels.fontFamily'                = 'buttons.labels.fontFamily'
    'percentageLabels.fontSize'                  = 'buttons.labels.fontSize'
    'percentageLabels.spacing'                   = 'buttons.labels.spacing'
    'precisionScrolling.stepPercent'             = 'buttons.precisionScrolling.stepPercent'
    'precisionScrolling.deltaPerStep'            = 'buttons.precisionScrolling.deltaPerStep'
    'iconTheme.batteryResourceDllPath'           = 'buttons.iconFiles.battery'
    'iconTheme.volumeResourceFilePath'           = 'buttons.iconFiles.volume'
    'userList.showNativeTransientStatus'         = 'userListExtras.transientMessages'
    'userList.showPendingRemoteAttempt'          = 'userListExtras.pendingSessions'
    'userList.alwaysShowQualifiedName'           = 'userListExtras.qualifiedNames'
    'userList.sessionDetails'                    = 'userListExtras.sessionDetails'
    'userList.compactUnsignedRows'               = 'userListExtras.compactRows'
    'userList.compactUnsignedRowHeight'          = 'userListExtras.compactRowHeight'
    'userList.fallbackRefreshIntervalMs'         = 'userListExtras.experiments.refreshIntervalMs'
    'nonNativeUserList.liveSessionRowUpdates'    = 'userListExtras.liveUpdates'
    'nonNativeUserList.adaptiveRepairCoalescing' = 'userListExtras.experiments.repairCoalescing'
    'nonNativeUserList.identityGuardedRowReuse'  = 'userListExtras.experiments.rowReuse'
    'rowLayout.enabled'                          = 'userListExtras.rowLayout.enabled'
    'rowLayout.lines'                            = 'userListExtras.rowLayout.lines'
    'rowLayout.order'                            = 'userListExtras.rowLayout.order'
    'rowLayout.customText'                       = 'userListExtras.rowLayout.customText'
    'rowLayout.customAccountTexts'               = 'userListExtras.rowLayout.customAccountTexts'
    'customRowDetails.sessionId'                 = 'userListExtras.details.sessionId'
    'customRowDetails.connection'                = 'userListExtras.details.connection'
    'customRowDetails.wtsState'                  = 'userListExtras.details.wtsState'
    'customRowDetails.station'                   = 'userListExtras.details.station'
    'customRowDetails.protocol'                  = 'userListExtras.details.protocol'
    'customRowDetails.lockState'                 = 'userListExtras.details.lockState'
    'customRowDetails.vmLoggedIn'                = 'userListExtras.details.vmLoggedIn'
    'customRowDetails.vmStatusVisible'           = 'userListExtras.details.vmStatusVisible'
    'customRowDetails.vmLogonStatus'             = 'userListExtras.details.vmLogonStatus'
    'volume.uiHandoff'                           = 'diagnostics.volumeUiHandoff'
}

$found = $false
foreach ($id in 'local@logonui-tweaks', 'logonui-tweaks') {
    $path = "$ModsKey\$id\Settings"
    if (-not (Test-Path -LiteralPath $path)) { continue }
    $found = $true
    $key = Get-Item -LiteralPath $path
    $names = $key.GetValueNames()
    $copied = 0
    foreach ($old in $moved.Keys) {
        if ($names -notcontains $old) { continue }
        $new = $moved[$old]
        $kind = $key.GetValueKind($old)
        $value = $key.GetValue($old)
        if ($PSCmdlet.ShouldProcess("$id\$new", "Set to '$value' (from $old)")) {
            New-ItemProperty -LiteralPath $path -Name $new -Value $value -PropertyType $kind -Force | Out-Null
            $copied++
        }
    }
    Write-Output "${id}: copied $copied of the $($moved.Count) moved settings."
}
if (-not $found) {
    Write-Output 'No LogonUI Tweaks settings in the registry: the mod is not installed, was removed, or Windhawk is portable.'
}
