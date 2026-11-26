# One MCU per invocation. Requires AVRDUDE on PATH (or -Avrdude full path).
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true,Position=0)][ValidateSet('m2560','m16u2')][string]$Mcu,
    [ValidateSet('usbasp','arduinoisp')][string]$Programmer = 'usbasp',
    [string]$Port,
    [string]$Avrdude = 'avrdude.exe'
)
$ErrorActionPreference = 'Stop'
try {
    if ($Programmer -eq 'arduinoisp') {
        if ($Port -notmatch '^COM[1-9][0-9]*$') { throw 'Specify the ArduinoISP serial port, e.g. -Port COM5.' }
        $options = @('-c','stk500v1','-P',$Port,'-b','19200')
    } else {
        if ($Port) { throw '-Port is only for arduinoisp.' }
        $options = @('-c','usbasp','-B','10')
    }
    $exe = (Get-Command -Name $Avrdude -CommandType Application -ErrorAction Stop).Source
    Push-Location (Join-Path $PSScriptRoot '../..')
    try {
        $hex = "build/arduino_mega2560__$Mcu.hex"
        if (!(Test-Path -LiteralPath $hex -PathType Leaf) -or (Get-Item -LiteralPath $hex).Length -eq 0) { throw "Missing $hex. Extract the matching release firmware ZIP first." }
        Write-Host "Selected $Mcu. Disconnect load power and external wiring; use the matching ICSP header and one board power source. ISP may erase bootloader and EEPROM."
        if ((Read-Host "Type $Mcu to confirm correct header and safe bench setup") -cne $Mcu) { throw 'Cancelled before backup.' }
        $backup = 'board-backups/' + $Mcu + '-' + [Guid]::NewGuid().ToString('N')
        New-Item -ItemType Directory -Path $backup -Force | Out-Null
        $reads = @('flash.hex','eeprom.hex','lfuse.txt','hfuse.txt','efuse.txt','lock.txt')
        $memory = @('flash','eeprom','lfuse','hfuse','efuse','lock')
        $argsRead = @()
        for ($i=0; $i -lt $reads.Count; $i++) {
            $format = if ($i -lt 2) {'i'} else {'h'}
            $argsRead += @('-U', ('{0}:r:{1}/{2}:{3}' -f $memory[$i],$backup,$reads[$i],$format))
        }
        & $exe @options -p $Mcu @argsRead
        if ($LASTEXITCODE -ne 0) { throw "AVRDUDE backup failed ($LASTEXITCODE). No write attempted." }
        foreach ($file in $reads) {
            $path = Join-Path $backup $file
            if (!(Test-Path -LiteralPath $path -PathType Leaf) -or (Get-Item -LiteralPath $path).Length -eq 0) { throw "Backup incomplete: $file" }
        }
        Write-Host "Backups: $backup (check lock bits and confirm the backups are usable before proceeding)."
        if ((Read-Host "Type FLASH to erase/program $Mcu with $hex") -cne 'FLASH') { throw 'Cancelled before write.' }
        & $exe @options -p $Mcu -U "flash:w:${hex}:i"
        if ($LASTEXITCODE -ne 0) { throw "AVRDUDE write/verify failed ($LASTEXITCODE). Stop and consult recovery guide." }
        Write-Host 'Write and verification completed. Remove power before moving the programmer. Repeat for the other MCU as needed.'
    } finally { Pop-Location }
} catch { Write-Error -ErrorAction Continue $_; exit 1 }
