# CD release of OREGON32.DLL. The build needs the VC4 libraries and extracted
# .res only. The original PE is used separately by compare-pe-images.ps1.

function Get-Oregon32DllImportOptions {
    # LINK 3.00 resolves the remaining CRT imports in order, starting with
    # GetCommandLineA. Pin the preceding slots so LINK generates the correct
    # IAT references in .text and the correct addresses in the map.
    $prefix = @(
        'GetACP@0', 'GetProcAddress@8', 'GetModuleHandleA@4', 'GetVersion@0',
        'ExitProcess@4', 'GetCurrentThreadId@0', 'TlsSetValue@8', 'TlsAlloc@0',
        'TlsFree@4', 'SetLastError@4', 'TlsGetValue@4', 'GetLastError@0',
        'HeapCreate@12', 'HeapDestroy@4', 'SetHandleCount@4', 'GetFileType@4',
        'GetStdHandle@4', 'GetStartupInfoA@4', 'DeleteCriticalSection@4',
        'GetModuleFileNameA@12', 'GetCPInfo@8'
    )
    foreach ($symbol in $prefix) { "/INCLUDE:__imp__$symbol" }
}

function Set-Oregon32DllImportNames {
    param([byte[]]$Image, [int]$Offset, [int]$Rva)

    # The CD stores the hint/name records in CRT discovery order, independently
    # of IAT slot order. The two orders exchange GetACP and GetCommandLineA.
    $lookup = $Offset + [BitConverter]::ToInt32($Image, $Offset) - $Rva
    $address = $Offset + [BitConverter]::ToInt32($Image, $Offset + 16) - $Rva
    $first = [BitConverter]::ToInt32($Image, $lookup)
    $records = @{}
    for ($i = 0; $i -le 21; ++$i) {
        $start = [BitConverter]::ToInt32($Image, $lookup + 4 * $i)
        $end = [BitConverter]::ToInt32($Image, $lookup + 4 * ($i + 1))
        if ($start -ne [BitConverter]::ToInt32($Image, $address + 4 * $i) -or
            $start -lt $Rva -or $end -le $start -or $end -gt $Rva + 0x420) {
            throw "Unexpected VC4 hint/name layout at KERNEL32 import $i."
        }
        $record = New-Object byte[] ($end - $start)
        [Array]::Copy($Image, $Offset + $start - $Rva, $record, 0, $record.Length)
        $records[$i] = $record
    }

    $next = $first
    foreach ($slot in (@(21) + (1..20) + @(0))) {
        $record = $records[$slot]
        $record.CopyTo($Image, $Offset + $next - $Rva)
        foreach ($table in $lookup, $address) {
            [BitConverter]::GetBytes([int]$next).CopyTo($Image, $table + 4 * $slot)
        }
        $next += $record.Length
    }
}

. (Join-Path $PSScriptRoot "oregon32-resource-time.ps1")

function New-Oregon32DllImage {
    param([string]$LinkedPath, [string]$OutputPath)

    $image = [IO.File]::ReadAllBytes($LinkedPath)
    $pe = [BitConverter]::ToInt32($image, 0x3c)
    if ([BitConverter]::ToInt32($image, $pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($image, $pe + 24) -ne 0x10b -or
        [BitConverter]::ToUInt16($image, $pe + 6) -ne 6) {
        throw "Expected the six-section PE32 resource DLL."
    }
    [BitConverter]::GetBytes(826427369).CopyTo($image, $pe + 8)
    $sections = $pe + 24 + [BitConverter]::ToUInt16($image, $pe + 20)
    for ($i = 0; $i -lt 6; ++$i) {
        $entry = $sections + 40 * $i
        $name = [Text.Encoding]::ASCII.GetString($image, $entry, 8).TrimEnd([char]0)
        $raw = [BitConverter]::ToInt32($image, $entry + 20)
        $rva = [BitConverter]::ToInt32($image, $entry + 12)
        switch ($name) {
            '.idata' { Set-Oregon32DllImportNames $image $raw $rva }
            '.rsrc'  {
                $size = [BitConverter]::ToInt32($image, $entry + 16)
                Set-Oregon32ResourceTime $image $raw $raw 826427309 ($raw + $size)
            }
        }
    }

    # Publish only a verified release image. A different CRT or a single
    # changed resource leaves just the diagnostic linker output.
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $hash = [BitConverter]::ToString($sha.ComputeHash($image)).Replace('-', '') }
    finally { $sha.Dispose() }
    if ($hash -ne '44982bcff6a5339e99e43ac07d4f41c144f1ab634deb8eba55f59afc0f06000d') {
        throw "Rebuilt DLL SHA-256 differs from the CD release ($hash)."
    }
    [IO.File]::WriteAllBytes($OutputPath, $image)
}
