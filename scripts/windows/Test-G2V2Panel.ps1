# SPDX-License-Identifier: GPL-3.0-or-later
<#
.SYNOPSIS
    Emulates the TCP identity and registration of a G2-V2 panel.
.DESCRIPTION
    Set Panel IP address in NereusSDR to this client's source IPv4 address.
    By default the script only tests the handshake. Use -TuneSteps in receive
    mode to check the VFO manually. The script sends no button or PTT events.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ipaddress]$ServerAddress,
    [ipaddress]$SourceAddress,
    [ValidateRange(1, 65535)]
    [int]$Port = 31001,
    [ValidateRange(1, 3600)]
    [int]$HoldSeconds = 10,
    [ValidateRange(-999, 999)]
    [int]$TuneSteps = 0
)

$ErrorActionPreference = 'Stop'
$registration = '9f2b6c5a-4d7e-4c3b-9a21-3f8d0e6b12c4'
$identity = 'ZZZS0501001;'
$client = [Net.Sockets.TcpClient]::new($ServerAddress.AddressFamily)
$encoding = [Text.Encoding]::ASCII

try {
    if ($SourceAddress) {
        $client.Client.Bind([Net.IPEndPoint]::new($SourceAddress, 0))
    }

    try {
        $connection = $client.ConnectAsync($ServerAddress, $Port)
        $connected = $connection.Wait(3000)
    } catch {
        $cause = $_.Exception
        while ($cause.InnerException) { $cause = $cause.InnerException }
        throw "TCP connection to ${ServerAddress}:${Port} failed: $($cause.Message)"
    }
    if (!$connected) { throw "TCP connection to ${ServerAddress}:$Port timed out." }
    Write-Output "TCP connected from $($client.Client.LocalEndPoint) to $($client.Client.RemoteEndPoint)"
    $stream = $client.GetStream()
    $stream.WriteTimeout = 3000
    function Send-Frame([string]$frame) {
        $bytes = $encoding.GetBytes($frame)
        $stream.Write($bytes, 0, $bytes.Length)
    }

    # Saturn p2app sends the identity first and then registers the panel.
    Send-Frame "${identity}ZZGA$registration;"
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $deadline = 5000
    $registered = $false
    $buffer = ''
    $bytes = [byte[]]::new(1024)
    while ($clock.ElapsedMilliseconds -lt $deadline) {
        if (!$client.Client.Poll(100000, [Net.Sockets.SelectMode]::SelectRead)) { continue }
        $length = $stream.Read($bytes, 0, $bytes.Length)
        if ($length -eq 0) { throw 'The listener closed the panel connection. Check the configured Panel IP and whether another panel is connected.' }
        $buffer += $encoding.GetString($bytes, 0, $length)
        if ($buffer.Length -gt 4096) { throw 'Unexpected CAT response length.' }
        while (($end = $buffer.IndexOf(';')) -ge 0) {
            $frame = $buffer.Substring(0, $end + 1)
            $buffer = $buffer.Substring($end + 1)
            Write-Output "RX $frame"
            if ($frame -eq 'ZZZS;') { Send-Frame $identity }
            if (!$registered -and $frame -eq "ZZGA$registration;") {
                $registered = $true
                Write-Output 'G2-V2 registration acknowledged. Emulated hardware 1, firmware 1.'
                if ($TuneSteps) {
                    $direction = if ($TuneSteps -gt 0) { 'U' } else { 'D' }
                    $command = 'ZZZ{0}{1:000};' -f $direction, [Math]::Abs($TuneSteps)
                    Send-Frame $command
                    Write-Output "TX $command (check the receive VFO)"
                }
                $deadline = $clock.ElapsedMilliseconds + $HoldSeconds * 1000
            }
        }
    }
    if (!$registered) { throw 'No registration acknowledgement from the listener.' }
    Send-Frame "ZZGR$registration;"
    Write-Output 'G2-V2 panel disconnected.'
} finally {
    $client.Dispose()
}
