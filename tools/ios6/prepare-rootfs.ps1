# Prepare an iPad 2 iOS 6.1.3 root filesystem for the SM-T110 -- on Windows,
# natively, without WSL.
#
#   .\prepare-rootfs.ps1 -Ipsw "C:\path\iPad2,1_6.1.3_10B329_Restore.ipsw"
#
# The dmg name and the key default to iOS 6.1.3 (10B329) iPad2,1, the build this
# project targets, so neither has to be typed. Pass -Dmg / -Key only for another
# build.
#
# Apple's files are never redistributed: this uses your own IPSW and your own
# copy of the key. Output: build\rootfs\root.hfs, the card's partition 2.
#
# Needs: 7-Zip (extracting the dmg), and dmg.exe + hfsplus.exe. On Windows the
# usual builds are the .NET ports:
#   dmg    https://github.com/planetbeing/libdmg-hfsplus  (needs a Linux/WSL build)
#   hfsplus https://github.com/planetbeing/libdmg-hfsplus (same)
# If you have neither, the script stops and says so -- it does not pretend.
#
# The alternative that always works on Windows is the card image route:
# build the image once on any Linux (CI does), then write it with Win32DiskImager.

[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Ipsw,
    # The root filesystem image inside the ipsw. Every ipsw holds three dmgs and
    # only one is the root; this is the 10B329 one, 803633664 bytes.
    [string]$Dmg = '048-2634-005.dmg',
    # Published per device and build; not a secret, but not ours to ship either.
    [string]$Key = '70f5ac054bf50a522fd39071f6acbd92954804599c1507b881d7d9c4026005e3867bfab0',
    [int]$SizeMb = 2048,
    [string]$Out
)

$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$build = if ($Out) { Split-Path -Parent $Out } else { Join-Path $here '..\..\build' }
$work  = Join-Path $build 'ios\10B329'
$rootfs = if ($Out) { $Out } else { Join-Path $build 'rootfs\root.hfs' }
New-Item -ItemType Directory -Force -Path $work, (Split-Path -Parent $rootfs) | Out-Null

if (-not (Test-Path $Ipsw)) { throw "no such IPSW: $Ipsw" }

# 1. Pull the root filesystem dmg out of the ipsw. 7-Zip reads ipsw (a zip)
#    and the dmg inside it.
$dmgPath = Join-Path $work $Dmg
if (-not (Test-Path $dmgPath)) {
    $sevenZip = @(
        'C:\Program Files\7-Zip\7z.exe',
        'C:\Program Files (x86)\7-Zip\7z.exe'
    ) | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $sevenZip) {
        $cmd = Get-Command 7z.exe -ErrorAction SilentlyContinue
        if ($cmd) { $sevenZip = $cmd.Source }
    }
    if (-not $sevenZip) { throw "7-Zip not found: install it, or extract $Dmg from the ipsw yourself into $work" }
    Write-Host "extracting $Dmg"
    & $sevenZip e $Ipsw "-o$work" $Dmg -y | Out-Null
    if (-not (Test-Path $dmgPath)) { throw "$Dmg is not inside $Ipsw" }
}

# A restore ramdisk is about 10 MB; the root filesystem is 766 MB. Catching the
# mix-up here saves a card write and an hour of guessing.
$dmgSize = (Get-Item $dmgPath).Length
if ($dmgSize -lt 100MB) {
    throw @"
$Dmg is only $([math]::Round($dmgSize/1MB)) MB: that is a restore ramdisk, not the
root filesystem. In the 10B329 ipsw the root is 048-2634-005.dmg (803633664 bytes).
List them with:  7z l `"$Ipsw`" | Select-String dmg
"@
}

# 2. Decrypt. A FileVault image starts with 'encrcdsa'; a plain one is copied.
$magic = [System.Text.Encoding]::ASCII.GetString((Get-Content $dmgPath -Encoding Byte -TotalCount 8))
$raw = Join-Path $work 'rootfs.hfs'
if ($magic -eq 'encrcdsa') {
    $dmgTool = Get-Command dmg.exe -ErrorAction SilentlyContinue
    if (-not $dmgTool) { $dmgTool = Get-Command dmg -ErrorAction SilentlyContinue }
    if (-not $dmgTool) {
        throw @"
dmg.exe not found, so the root filesystem cannot be decrypted on this machine.
Two ways forward:
  a) install libdmg-hfsplus and put dmg.exe on PATH;
  b) use the Linux route once (WSL, a VM, or CI): prepare-rootfs.sh, then write
     the resulting root.hfs to the card from Windows with Win32DiskImager.
"@
    }
    Write-Host "decrypting $Dmg"
    & $dmgTool.Source extract $dmgPath $raw -k $Key | Select-Object -Last 3
} else {
    Write-Host "$Dmg is not encrypted: copying"
    Copy-Item $dmgPath $raw -Force
}

# 3. Grow and set the fstab the kernel expects (root = the card's p2).
$hfs = Get-Command hfsplus.exe -ErrorAction SilentlyContinue
if (-not $hfs) { $hfs = Get-Command hfsplus -ErrorAction SilentlyContinue }
Copy-Item $raw $rootfs -Force
if ($hfs) {
    & $hfs.Source $rootfs grow ($SizeMb * 1024 * 1024) | Out-Null
    $fstab = Join-Path $work 'fstab'
    Set-Content -Path $fstab -Value "/dev/disk0s2 / hfs rw 0 1" -Encoding ASCII -NoNewline
    & $hfs.Source $rootfs rm /etc/fstab 2>$null | Out-Null
    & $hfs.Source $rootfs add $fstab /etc/fstab | Out-Null
    Write-Host "volume contents:"
    & $hfs.Source $rootfs ls /
} else {
    Write-Warning "hfsplus.exe not found: the volume is NOT grown and /etc/fstab is not set. Get the tool, or prepare the image on Linux."
}

$size = [math]::Round((Get-Item $rootfs).Length / 1MB)
Write-Host "`nroot filesystem: $rootfs ($size MiB)"
Write-Host "next: write it to partition 2 of the card with Win32DiskImager,"
Write-Host "      or push it over adb in TWRP."
