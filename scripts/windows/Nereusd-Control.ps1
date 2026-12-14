#requires -Version 5.1
param(
    [string] $CoreExe = 'C:\HAM-RADIO\SDR\OpenHPSDR\NereusSDR\nereusd.exe',
    [string] $Config = '',
    [string] $Profile = ''
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$commands = @(
    @{ Label='Core-Status'; Args=@('status'); Help='Zeigt Funkgerät, Fernzugriff, Kopplung und Statusseite des laufenden Cores.' }
    @{ Label='Kopplung anzeigen'; Args=@('pairing','show'); Help='Zeigt den Kopplungsstatus und gegebenenfalls den aktuellen Code.' }
    @{ Label='Kopplung öffnen'; Args=@('pairing','open'); Help='Öffnet die Kopplung für ein neues Gerät.' }
    @{ Label='Kopplung schließen'; Args=@('pairing','close'); Help='Schließt ein erneut geöffnetes Kopplungsfenster.' }
    @{ Label='Gekoppelte Geräte'; Args=@('devices'); Help='Zeigt Geräte, deren IDs und den letzten Kontakt an.' }
    @{ Label='Gerät entfernen'; Args=@('devices','revoke'); Help='Entzieht dem gewählten Gerät den Zugriff.'; Device=$true
       Confirm='Diesem Gerät den Zugriff entziehen und seine Verbindung trennen?' }
    @{ Label='Altes Token stilllegen'; Args=@('token','retire'); Help='Legt das bisherige Zugriffstoken still.'
       Confirm='Das alte Zugriffstoken stilllegen? Darüber angemeldete Clients werden getrennt.' }
    @{ Label='Kopplungen zurücksetzen'; Args=@('reset','--unclaimed','--yes'); Help='Entfernt alle Geräte, deaktiviert das Token und öffnet die Kopplung.'
       Confirm='Alle Geräte entfernen, alle Clients trennen und die Kopplung neu öffnen?' }
    @{ Label='Funkgerät an Desktop zurückgeben'; Args=@('release'); Help='Fordert die Rückgabe des Funkgeräts vom Hintergrund-Core an.'
       Confirm='Funkgerät an den Desktop zurückgeben? Der Core kann dabei seine Funkverbindung freigeben.' }
    @{ Label='Programmversion'; Args=@('--version'); Help='Zeigt die Version der gewählten nereusd.exe.' }
    @{ Label='Build-Information'; Args=@('--build-info'); Help='Zeigt Programmversion und Quellcode-Stand der gewählten EXE.' }
    @{ Label='Kommandozeilenhilfe'; Args=@('--help'); Help='Zeigt Befehle und Startoptionen der gewählten EXE.' }
)

function New-CoreStartInfo {
    param([string] $Executable, [string] $ConfigPath, [string] $ProfileName, [string[]] $CommandArgs)

    if (!(Test-Path -LiteralPath $Executable -PathType Leaf) -or
        [IO.Path]::GetFileName($Executable) -ine 'nereusd.exe') {
        throw 'Wähle die vorhandene Datei nereusd.exe aus.'
    }
    if ($ConfigPath -and !(Test-Path -LiteralPath $ConfigPath -PathType Leaf)) {
        throw 'Die angegebene Konfigurationsdatei existiert nicht.'
    }
    if ($ProfileName -and $ProfileName -notmatch '^[A-Za-z0-9_-]+$') {
        throw 'Der Profilname darf Buchstaben, Ziffern, Bindestriche und Unterstriche enthalten.'
    }
    $start = [System.Diagnostics.ProcessStartInfo]::new()
    $start.FileName = (Resolve-Path -LiteralPath $Executable).Path
    $start.WorkingDirectory = [IO.Path]::GetDirectoryName($start.FileName)
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = [Text.Encoding]::UTF8
    $start.StandardErrorEncoding = [Text.Encoding]::UTF8
    $coreArgs = @()
    if ($ConfigPath) { $coreArgs += '--config', (Resolve-Path -LiteralPath $ConfigPath).Path }
    if ($ProfileName) { $coreArgs += '--profile', $ProfileName }
    $coreArgs += $CommandArgs
    # Windows filenames cannot contain quotes. Profile names and command tokens are validated.
    $start.Arguments = ($coreArgs | ForEach-Object { '"' + $_ + '"' }) -join ' '
    return $start
}

$form = [Windows.Forms.Form]::new()
$form.Text = 'NereusSDR Core-Verwaltung'
$form.StartPosition = 'CenterScreen'
$form.MinimumSize = [Drawing.Size]::new(700, 500)
$form.ClientSize = [Drawing.Size]::new(840, 620)
$form.Font = [Drawing.Font]::new('Segoe UI', 10)
$form.BackColor = [Drawing.Color]::FromArgb(242, 245, 248)
$form.AutoScaleMode = 'Dpi'

$layout = [Windows.Forms.TableLayoutPanel]::new()
$layout.Dock = 'Fill'
$layout.Padding = [Windows.Forms.Padding]::new(20)
$layout.ColumnCount = 1
$layout.RowCount = 8
foreach ($height in 42, 30, 106, 38, 40, 35, 29) {
    [void]$layout.RowStyles.Add([Windows.Forms.RowStyle]::new('Absolute', $height))
}
[void]$layout.RowStyles.Add([Windows.Forms.RowStyle]::new('Percent', 100))
$form.Controls.Add($layout)

function New-Label {
    param([string] $Text)
    $label = [Windows.Forms.Label]::new()
    $label.Text = $Text
    $label.Dock = 'Fill'
    $label.TextAlign = 'MiddleLeft'
    return $label
}

$heading = New-Label 'NereusSDR Core-Verwaltung'
$heading.Font = [Drawing.Font]::new('Segoe UI', 17, [Drawing.FontStyle]::Bold)
$layout.Controls.Add($heading, 0, 0)
$layout.Controls.Add((New-Label 'Lokale Befehle für den laufenden nereusd-Core'), 0, 1)

$target = [Windows.Forms.TableLayoutPanel]::new()
$target.Dock = 'Fill'
$target.ColumnCount = 3
$target.RowCount = 3
[void]$target.ColumnStyles.Add([Windows.Forms.ColumnStyle]::new('Absolute', 125))
[void]$target.ColumnStyles.Add([Windows.Forms.ColumnStyle]::new('Percent', 100))
[void]$target.ColumnStyles.Add([Windows.Forms.ColumnStyle]::new('Absolute', 105))
1..3 | ForEach-Object { [void]$target.RowStyles.Add([Windows.Forms.RowStyle]::new('Percent', 33.33)) }
$layout.Controls.Add($target, 0, 2)

$exeField = [Windows.Forms.TextBox]::new()
$exeField.Text = $CoreExe
$confField = [Windows.Forms.TextBox]::new()
$confField.Text = $Config
$profileField = [Windows.Forms.TextBox]::new()
$profileField.Text = $Profile

function Add-TargetRow {
    param([int] $Row, [string] $Label, $Field, [string] $Filter)
    $target.Controls.Add((New-Label $Label), 0, $Row)
    $Field.Dock = 'Fill'
    $target.Controls.Add($Field, 1, $Row)
    if ($Filter) {
        $browse = [Windows.Forms.Button]::new()
        $browse.Text = 'Auswählen…'
        $browse.Dock = 'Fill'
        $browse.Add_Click({
            $dialog = [Windows.Forms.OpenFileDialog]::new()
            try {
                $dialog.Filter = $Filter
                $dialog.CheckFileExists = $true
                if ($dialog.ShowDialog($form) -eq 'OK') { $Field.Text = $dialog.FileName }
            } finally { $dialog.Dispose() }
        }.GetNewClosure())
        $target.Controls.Add($browse, 2, $Row)
    }
}
Add-TargetRow 0 'Core-Programm' $exeField 'NereusSDR Core (nereusd.exe)|nereusd.exe'
Add-TargetRow 1 'Konfigurationsdatei' $confField 'Core-Konfiguration (*.conf)|*.conf|Alle Dateien (*.*)|*.*'
Add-TargetRow 2 'Profil (optional)' $profileField ''

$actions = [Windows.Forms.TableLayoutPanel]::new()
$actions.Dock = 'Fill'
$actions.ColumnCount = 2
[void]$actions.ColumnStyles.Add([Windows.Forms.ColumnStyle]::new('Percent', 100))
[void]$actions.ColumnStyles.Add([Windows.Forms.ColumnStyle]::new('Absolute', 120))
$layout.Controls.Add($actions, 0, 3)
$choice = [Windows.Forms.ComboBox]::new()
$choice.DropDownStyle = 'DropDownList'
$choice.Dock = 'Fill'
foreach ($command in $commands) { [void]$choice.Items.Add($command.Label) }
$actions.Controls.Add($choice, 0, 0)
$run = [Windows.Forms.Button]::new()
$run.Text = 'Ausführen'
$run.Dock = 'Fill'
$actions.Controls.Add($run, 1, 0)

$description = New-Label ''
$layout.Controls.Add($description, 0, 4)
$device = [Windows.Forms.TextBox]::new()
$device.Dock = 'Fill'
$device.AccessibleName = 'Geräte-ID'
$layout.Controls.Add($device, 0, 5)
$result = New-Label 'Ausgabe'
$layout.Controls.Add($result, 0, 6)
$output = [Windows.Forms.TextBox]::new()
$output.Dock = 'Fill'
$output.Multiline = $true
$output.ReadOnly = $true
$output.ScrollBars = 'Both'
$output.WordWrap = $false
$output.Font = [Drawing.Font]::new('Consolas', 10)
$output.AccessibleName = 'Befehlsausgabe'
$layout.Controls.Add($output, 0, 7)

$operation = @{ Process=$null; Out=$null; Err=$null }
$timer = [Windows.Forms.Timer]::new()
$timer.Interval = 100
$choice.Add_SelectedIndexChanged({
    $command = $commands[$choice.SelectedIndex]
    $description.Text = $command.Help
    $device.Visible = [bool]$command.Device
})
$choice.SelectedIndex = 0

$run.Add_Click({
    try {
        $command = $commands[$choice.SelectedIndex]
        $commandArgs = @($command.Args)
        if ($command.Device) {
            $id = $device.Text.Trim()
            if ($id -notmatch '^[0-9A-Fa-f]{64}$') {
                throw 'Kopiere die vollständige Geräte-ID aus „Gekoppelte Geräte“.'
            }
            $commandArgs += $id
        }
        $start = New-CoreStartInfo $exeField.Text.Trim() $confField.Text.Trim() $profileField.Text.Trim() $commandArgs
        if ($command.Confirm -and [Windows.Forms.MessageBox]::Show(
            $form, $command.Confirm, $command.Label, 'YesNo', 'Warning', 'Button2'
        ) -ne 'Yes') { return }
        $operation.Process = [Diagnostics.Process]::Start($start)
        $operation.Out = $operation.Process.StandardOutput.ReadToEndAsync()
        $operation.Err = $operation.Process.StandardError.ReadToEndAsync()
        $output.Clear()
        $result.Text = 'Läuft: nereusd ' + ($commandArgs -join ' ')
        $run.Enabled = $false
        $timer.Start()
    } catch {
        if ($operation.Process) { $operation.Process.Dispose() }
        $operation.Process = $null
        $result.Text = 'Befehl konnte nicht gestartet werden'
        $output.Text = $_.Exception.Message
        $run.Enabled = $true
    }
})
$timer.Add_Tick({
    $process = $operation.Process
    if (!$process.HasExited -or !$operation.Out.IsCompleted -or !$operation.Err.IsCompleted) { return }
    $timer.Stop()
    try {
        $parts = @($operation.Out.GetAwaiter().GetResult(), $operation.Err.GetAwaiter().GetResult())
        $output.Text = (($parts | Where-Object { $_ } | ForEach-Object { $_.TrimEnd() }) -join "`r`n") -replace '\r?\n', "`r`n"
        $result.Text = if ($process.ExitCode -eq 0) { 'Ausgabe · erfolgreich' } else { "Ausgabe · Exitcode $($process.ExitCode)" }
    } catch {
        $result.Text = 'Ausgabe konnte nicht gelesen werden'
        $output.Text = $_.Exception.Message
    } finally {
        $process.Dispose()
        $operation.Process = $null
        $run.Enabled = $true
    }
})
$form.AcceptButton = $run
try {
    [void]$form.ShowDialog()
} finally {
    $timer.Dispose()
    if ($operation.Process) { $operation.Process.Dispose() }
    $form.Dispose()
}
