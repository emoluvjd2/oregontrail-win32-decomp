. (Join-Path $PSScriptRoot "oregon32-resource-time.ps1")

# Order the original program's translation units by the earliest function
# attributed to each. The checker resolves the object for unqualified symbols.
# The matcher PE and its map do not participate in the product link.
function Get-Oregon32ExeLayout {
    param([string]$CandidateDirectory, [object[]]$Objects)

    $path = Join-Path $CandidateDirectory "function-match-results.csv"
    $manifest = Join-Path $PSScriptRoot "functions.vc40-real-cpp.csv"
    $hash = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash
    $rows = @(Import-Csv -LiteralPath $path | Where-Object { $_.program -eq "Oregon32.exe" } |
        Sort-Object { [Convert]::ToInt32($_.original_rva, 16) })
    $expected = @(Import-Csv -LiteralPath $manifest | Where-Object { $_.program -eq "Oregon32.exe" })
    if ($rows.Count -eq 0 -or $rows.Count -ne $expected.Count) {
        throw "Run the full function matcher before requesting CD order."
    }
    $byAddress = @{}
    foreach ($row in $expected) { $byAddress[[Convert]::ToInt32($row.original_rva, 16)] = $row.candidate_symbol }

    # Some complete callbacks have only their cleanup entries in the manifest.
    $callbackOwners = '?RestDlgProc@@YGHPAXIIJ@Z', '?ChangeRationsDlgProc@@YGHPAXIIJ@Z', '?ChangePaceDlgProc@@YGHPAXIIJ@Z'
    $order = [Collections.Generic.List[string]]::new()
    $ranks = @{}
    $symbols = [Collections.Generic.List[string]]::new()
    $emitted = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($row in $rows) {
        $original = [Convert]::ToInt32($row.original_rva, 16)
        if ($row.result_schema_version -ne 4 -or $row.manifest_sha256 -ne $hash -or
            $row.verification_status -notin "pass", "allowed_wip" -or
            $row.candidate_symbol -cne $byAddress[$original] -or
            $row.candidate_symbol -cnotmatch '^([A-Za-z_?$@0-9.]+)(?:\s*\+\s*0x[0-9A-Fa-f]+)?$') {
            throw "Invalid or stale CD order input at $($row.original_rva). Regenerate '$path'."
        }
        $byAddress.Remove($original)
        $name = $Matches[1]
        if ($seen.Add($name)) { $symbols.Add($name) }
        # An offset-only cleanup entry can appear before the owner's own row.
        if ($original -lt 0x30500 -and
            ($row.candidate_symbol -ceq $name -or $name -cin $callbackOwners) -and
            $emitted.Add($name)) {
            # VC4 emits the message formatter's two file-scope initializers
            # in separate COMDATs immediately before the supply list.
            if ($original -eq 0x1a300) {
                $order.Add('$E29')
                $order.Add('$E28')
            }
            # The compiler emits a separate constructor just before the
            # pronoun cache refresh method. It has no row of its own.
            if ($original -eq 0x1aac0) {
                $order.Add('??0CUserMessage@@QAE@XZ')
            }
            # VC4 prefixes C names with one underscore when reading /ORDER.
            $order.Add(($name -replace '^_', ''))
        }
        # Place exception metadata with the code that owns the cleanup.
        # The bitmap helpers and brush setup occur earlier in .text.
        if (-not $ranks.ContainsKey($row.candidate_object) -or
            $name -cin @('??1MainWindow@@QAE@XZ',
                        '?TitleDlgProc@@YGHPAXIIJ@Z')) {
            $ranks[$row.candidate_object] = $original
        }
    }
    # The two common dialog import thunks precede the CRT on the CD.
    $order.Add('GetOpenFileNameA@4')
    $order.Add('GetSaveFileNameA@4')
    # Main's storage follows the common dialog strings.
    $ranks['src_otwin_app_app_option_state_runtime.obj'] =
        $ranks['src_otwin_app_gendlg.obj'] + 1
    # The comma separator follows the saved journey signature and pointer.
    $journeyData = 'src_otwin_trail_copy_trail_date_names.obj'
    $ranks['src_otwin_trail_refresh_game_date_text.obj'] = $ranks[$journeyData] + 1
    # Keep the profile strings with their dialogs. WinMain owns the wave
    # and MIDI parameters preceding firstShop and the playback flag.
    $ranks['src_otwin_app_application_message_dispatch.obj'] =
        $ranks['src_otwin_audio_play_current_route_audio_cue.obj'] + 1
    # STORE.CPP's static dialog procedure follows the playback flag.
    $ranks['src_otwin_audio_wave_playback.obj'] = $ranks['src_otwin_trade_store.obj'] - 1
    # The trade format precedes the river variables. The party messages
    # immediately precede monthdays and basecosts in the journey data.
    $trade = 'src_otwin_trade_trade.obj'
    $ranks['src_otwin_trail_format_delay_days_text.obj'] = $ranks[$trade] + 1
    $ranks['src_otwin_river_rivmodel.obj'] = $ranks[$trade] + 2
    $ranks['src_otwin_trail_travel_commands.obj'] =
        $ranks['src_otwin_app_welcome_dialog_callback.obj'] + 1
    $ranks['src_otwin_app_utility_stubs.obj'] = $ranks['src_otwin_app_legends.obj'] + 1
    # The grave names follow the epitaph dialog's text in the INI key pool.
    $epitaph = 'src_otwin_trail_epitaph_dialog_callback.obj'
    $ranks['src_otwin_trail_graves.obj'] = $ranks[$epitaph] + 1
    $ranks['src_otwin_trail_travel_buttons.obj'] =
        $ranks['src_otwin_trail_trail_restore_view_after_river_crossing_runtime.obj'] + 1
    # The MCI diagnostics follow the journal text export strings.
    $ranks['src_otwin_audio_mciwrap.obj'] =
        $ranks['src_otwin_app_loadsave.obj'] + 1
    $ordered = @($Objects | Sort-Object {
        if ($ranks.ContainsKey($_.ObjectName)) { $ranks[$_.ObjectName] } else { [int]::MaxValue }
    }, ObjectName)
    return [pscustomobject]@{ Objects = $ordered; Symbols = $symbols; Order = $order }
}

function New-Oregon32EventObject {
    param([string]$CandidateDirectory, [string]$Destination)

    # VC4 LINK ignores private names in /ORDER. Publish only the two compiler
    # initializers in a separate link input. Keep the compiler output intact.
    $name = 'src_otwin_trail_usermsg.obj'
    $source = Join-Path $CandidateDirectory $name
    $output = Join-Path $Destination $name
    if ([IO.Path]::GetFullPath($source) -eq [IO.Path]::GetFullPath($output)) {
        throw 'The CD-order input must be separate from the compiler output.'
    }
    $original = [IO.File]::ReadAllBytes($source)
    if ($original.Length -lt 20 -or [BitConverter]::ToUInt16($original, 0) -ne 0x14c -or
        [BitConverter]::ToUInt16($original, 16) -ne 0) {
        throw 'Expected a VC4 i386 COFF object.'
    }
    $sections = [BitConverter]::ToUInt16($original, 2)
    $table = [BitConverter]::ToUInt32($original, 8)
    $count = [BitConverter]::ToUInt32($original, 12)
    if ($table -lt 20 + 40 * $sections -or $table + 18L * $count + 4 -gt $original.Length) {
        throw 'Invalid COFF symbol table.'
    }
    # Check the jump stub and the constructor thunk independently. The
    # compiler renumbers these private symbols when declarations change.
    $initializers = @{ '_$E29' = 5; '_$E28' = 10 }
    $offsets = @{}
    for ($i = 0; $i -lt $count; ) {
        $p = $table + 18 * $i
        $aux = $original[$p+17]
        $i += 1 + $aux
        if ($i -gt $count) { throw 'Invalid COFF auxiliary count.' }
        $symbol = [Text.Encoding]::ASCII.GetString($original, $p, 8).TrimEnd([char]0)
        if ($symbol -cnotin $initializers.Keys) { continue }
        $section = [BitConverter]::ToInt16($original, $p+12)
        $header = 20 + 40 * ($section - 1)
        if ($offsets.ContainsKey($symbol) -or $aux -ne 0 -or
            $original[$p+16] -ne 3 -or [BitConverter]::ToUInt16($original, $p+14) -ne 0x20 -or
            [BitConverter]::ToUInt32($original, $p+8) -ne 0 -or
            $section -le 0 -or $section -gt $sections -or
            [BitConverter]::ToUInt32($original, $header+16) -ne $initializers[$symbol] -or
            [Text.Encoding]::ASCII.GetString($original, $header, 8).TrimEnd([char]0) -cne '.text' -or
            ([BitConverter]::ToUInt32($original, $header+36) -band 0x1020) -ne 0x1020) {
            throw "Unexpected VC4 initializer '$symbol'."
        }
        $offsets[$symbol] = $p + 16
    }
    if ($offsets.Count -ne 2) { throw 'Missing VC4 message initializers.' }
    $copy = $original.Clone()
    foreach ($offset in $offsets.Values) { $copy[$offset] = 2 }
    [IO.File]::WriteAllBytes($output, $copy)
    $audit = [IO.File]::ReadAllBytes($output)
    foreach ($offset in $offsets.Values) {
        if ($audit[$offset] -ne 2) { throw 'Initializer visibility was not set.' }
        $audit[$offset] = 3
    }
    if (-not [Linq.Enumerable]::SequenceEqual([byte[]]$audit, [byte[]]$original)) {
        throw 'CD link input changed outside initializer storage classes.'
    }
    [pscustomobject]@{
        name = $name
        path = $output
        input_sha256 = (Get-FileHash -LiteralPath $source).Hash
        output_sha256 = (Get-FileHash -LiteralPath $output).Hash
        storage_class_offsets = $offsets
    }
}

function New-Oregon32EventTableOrder {
    param([string]$CandidateDirectory, [string]$Destination)

    # LINK 3 /ORDER places ordered COMDATs before firstevent and lastevent,
    # which are ordinary constants. Order the individual .rdata contributions
    # within RNDEVENT instead. The section payloads and all fixups stay put.
    $classes = @(
        'CIndianHelp', 'CWrongTrail', 'CAbandonedWagon', 'CFog', 'CLostTrail',
        'CBrokenWheel', 'CBrokenLeg', 'CWagonFire', 'CSickOx', 'CSnakeBite',
        'CEatAnOx', 'CImpassableTrail', 'CGraveSite', 'CSpoiledMeat', 'CDustStorm',
        'CLostPerson', 'CBlizzard', 'CBrokenTongue', 'CBrokenArm', 'CThief',
        'CNoWater', 'CRoughTrail', 'CWellAgain', 'CHail', 'CThunderstorm',
        'CLostOx', 'CBrokenAxle', 'CBadWater', 'CSickPerson', 'CFoundFruit',
        'CNoGrass', 'CDeath', 'CSnowBound', 'CDeadOx'
    )
    $name = 'src_otwin_trail_rndevent.obj'
    $source = Join-Path $CandidateDirectory $name
    $output = Join-Path $Destination $name
    if ([IO.Path]::GetFullPath($source) -eq [IO.Path]::GetFullPath($output)) {
        throw 'The ordered event object must be separate from the compiler output.'
    }
    $inputBytes = [IO.File]::ReadAllBytes($source)
    $sections = [BitConverter]::ToUInt16($inputBytes, 2)
    $symbols = [BitConverter]::ToUInt32($inputBytes, 8)
    $count = [BitConverter]::ToUInt32($inputBytes, 12)
    $strings = $symbols + 18L * $count
    if ([BitConverter]::ToUInt16($inputBytes, 0) -ne 0x14c -or
        [BitConverter]::ToUInt16($inputBytes, 16) -ne 0 -or
        $symbols -lt 20 + 40 * $sections -or $strings + 4 -gt $inputBytes.Length -or
        $strings + [BitConverter]::ToUInt32($inputBytes, $strings) -ne $inputBytes.Length) {
        throw 'Expected a complete VC4 i386 object with a string table.'
    }
    $ascii = [Text.Encoding]::ASCII
    $tables = @{}
    $records = @{}
    for ($i = 0; $i -lt $count; ) {
        $p = $symbols + 18 * $i
        $aux = $inputBytes[$p+17]
        $i += 1 + $aux
        if ($i -gt $count) { throw 'Truncated RNDEVENT symbol.' }
        $section = [BitConverter]::ToInt16($inputBytes, $p+12)
        if ($section -le 0) { continue }
        if ($section -gt $sections) { throw 'Invalid RNDEVENT section number.' }
        $h = 20 + 40 * ($section - 1)
        if ($ascii.GetString($inputBytes, $h, 8).TrimEnd([char]0) -cne '.rdata') { continue }
        # Each 8-byte COMDAT owns one section symbol and one public vftable.
        if ([BitConverter]::ToUInt32($inputBytes, $h+16) -ne 8 -or
            [BitConverter]::ToUInt16($inputBytes, $h+32) -ne 2 -or
            [BitConverter]::ToUInt32($inputBytes, $h+36) -ne 0x40401040 -or
            [BitConverter]::ToUInt32($inputBytes, $p+8) -ne 0) {
            throw "Unexpected event table layout in section $section."
        }
        if ($inputBytes[$p+16] -eq 3 -and $aux -eq 1 -and
            $ascii.GetString($inputBytes, $p, 8).TrimEnd([char]0) -ceq '.rdata' -and
            $inputBytes[$p+18+14] -eq 2) {
            $records.Add($section, $p)
        } elseif ($inputBytes[$p+16] -eq 2 -and $aux -eq 0 -and
                  [BitConverter]::ToUInt32($inputBytes, $p) -eq 0) {
            $start = $strings + [BitConverter]::ToUInt32($inputBytes, $p+4)
            if ($start -lt $strings+4 -or $start -ge $inputBytes.Length) { throw 'Invalid vftable name.' }
            $end = [Array]::IndexOf($inputBytes, [byte]0, [int]$start)
            if ($end -le $start -or $ascii.GetString($inputBytes, $start, $end-$start) -cnotmatch '^\?\?_7(C\w+)@@6B@$' -or
                $Matches[1] -cnotin $classes) { throw 'Unknown RNDEVENT vftable.' }
            $tables.Add($Matches[1], @{ index = $section; symbol = $p })
        } else {
            throw 'Unexpected symbol in an RNDEVENT table section.'
        }
    }
    $slots = @($records.Keys | Sort-Object)
    if ($slots.Count -ne 34 -or $tables.Count -ne 34 -or
        @($tables.Values.index | Sort-Object -Unique).Count -ne 34) {
        throw 'Expected 34 distinct event class tables.'
    }
    $copy = $inputBytes.Clone()
    for ($i = 0; $i -lt $classes.Count; $i++) {
        $table = $tables[$classes[$i]]
        if (!$records.ContainsKey($table.index)) { throw 'Missing event section symbol.' }
        $from = 20 + 40 * ($table.index - 1)
        $to = 20 + 40 * ($slots[$i] - 1)
        [Array]::Copy($inputBytes, $from, $copy, $to, 40)
        foreach ($p in $records[$table.index], $table.symbol) {
            [BitConverter]::GetBytes([int16]$slots[$i]).CopyTo($copy, $p+12)
        }
    }
    [IO.File]::WriteAllBytes($output, $copy)
    # Invert the permutation on the disk copy and compare the entire object.
    $audit = [IO.File]::ReadAllBytes($output)
    $headers = $audit.Clone()
    for ($i = 0; $i -lt $classes.Count; $i++) {
        $table = $tables[$classes[$i]]
        [Array]::Copy($headers, 20+40*($slots[$i]-1), $audit, 20+40*($table.index-1), 40)
        foreach ($p in $records[$table.index], $table.symbol) {
            if ([BitConverter]::ToInt16($audit, $p+12) -ne $slots[$i]) { throw 'Wrong event section.' }
            [BitConverter]::GetBytes([int16]$table.index).CopyTo($audit, $p+12)
        }
    }
    if (-not [Linq.Enumerable]::SequenceEqual([byte[]]$audit, [byte[]]$inputBytes)) {
        throw 'Changing event table order altered the object contents.'
    }
    [pscustomobject]@{
        name = $name
        path = $output
        input_sha256 = (Get-FileHash -LiteralPath $source).Hash
        output_sha256 = (Get-FileHash -LiteralPath $output).Hash
        classes = $classes
    }
}

function New-Oregon32RuntimeArchive {
    param([string]$Linker, [string]$Libc, [string]$Destination)

    # The CD has KERNEL32's RtlUnwind thunk between strcpy and strlwr.
    # Resolve the last two CRT members from the original LIBC after KERNEL32.
    # Keep only the ANSI GUI startup in the first archive so LIB does not
    # resolve competing console, Unicode or DLL startup definitions.
    $tool = Join-Path (Split-Path -Parent $Linker) 'lib.exe'
    $directory = Join-Path $Destination 'runtime-first'
    [void][IO.Directory]::CreateDirectory($directory)
    $path = Join-Path $directory 'LIBC.LIB'
    if ([IO.Path]::GetFullPath($Libc) -eq [IO.Path]::GetFullPath($path)) {
        throw 'The runtime ordering archive must be separate from the VC4 library.'
    }
    $members = @('strlwr', 'aw_map', 'wwincrt0', 'wcrt0', 'crt0', 'dllcrt0') |
        ForEach-Object { "build\intel\st_obj\$_.obj" }
    $original = @(& $tool /nologo /list $Libc)
    if ($LASTEXITCODE -ne 0 -or @($original | Where-Object { $_ -in $members }).Count -ne 6) {
        throw "Unexpected VC4 runtime members in '$Libc'."
    }
    $options = @($members | ForEach-Object { "/REMOVE:$_" })
    # VC4 LIB reverses member order when it rebuilds an archive. A second
    # pass restores LIBC's original precedence for duplicate COMDATs.
    # In particular, assert.obj supplies the newline ahead of wperror.obj.
    $filtered = Join-Path $directory 'filtered.lib'
    if ([IO.Path]::GetFullPath($Libc) -eq [IO.Path]::GetFullPath($filtered)) {
        throw 'The intermediate archive must be separate from the VC4 library.'
    }
    $log = @(& $tool /nologo @options "/OUT:$filtered" $Libc 2>&1)
    if ($LASTEXITCODE -eq 0) {
        $log += @(& $tool /nologo "/OUT:$path" $filtered 2>&1)
    }
    $code = $LASTEXITCODE
    [IO.File]::WriteAllLines("$path.log", [string[]]$log)
    if ($code -ne 0) { throw "Failed to create '$path'. See '$path.log'." }
    $retained = @(& $tool /nologo /list $path)
    $expected = @($original | Where-Object { $_ -notin $members })
    if ($LASTEXITCODE -ne 0 -or (Compare-Object $expected $retained -CaseSensitive -SyncWindow 0)) {
        throw "Unexpected member list in '$path'."
    }
    [pscustomobject]@{
        path = $path
        deferred_or_unused = $members
        original_sha256 = (Get-FileHash -LiteralPath $Libc).Hash
        archive_sha256 = (Get-FileHash -LiteralPath $path).Hash
    }
}

function Get-Oregon32ExeMissingSymbols {
    param([string]$MapPath, [string[]]$Symbols)

    $present = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($line in [IO.File]::ReadLines($MapPath)) {
        if ($line -match '^\s+0001:[0-9a-f]+\s+(\S+)\s+[0-9a-f]{8}\s+') {
            [void]$present.Add($Matches[1])
        }
    }
    if ($present.Count -eq 0) { throw "No code symbols in '$MapPath'." }
    foreach ($symbol in $Symbols) {
        if (-not $present.Contains($symbol)) { $symbol }
    }
}

function Get-Oregon32ExeRetainedSymbols {
    param([string]$Linker, [string]$Directory, [string]$OutputStem,
          [string[]]$Arguments, [string[]]$Symbols)

    # Discover only the public functions LINK would discard. A caller can
    # reach a different COMDAT copy of an otherwise identical function.
    $map = "$OutputStem.scan.map"
    $probe = @($Arguments | Where-Object { $_ -notmatch '^/(MAP|OUT|DEF):' })
    $probe += "/MAP:$map", "/OUT:$OutputStem.scan.exe"
    Push-Location $Directory
    try {
        $log = @(& $Linker @probe 2>&1)
        $code = $LASTEXITCODE
    } finally {
        Pop-Location
    }
    [IO.File]::WriteAllLines("$OutputStem.scan.log", [string[]]$log)
    if ($code -ne 0) { throw "VC4 CD order trial link failed. See '$OutputStem.scan.log'." }
    Get-Oregon32ExeMissingSymbols $map $Symbols

    # Keep the import slots used by absolute IAT operands in the original
    # order, independent of the recovery objects that first request a symbol.
    $path = Join-Path $PSScriptRoot "oregon32-exe-imports.txt"
    $imports = @(Get-Content -LiteralPath $path | Where-Object { $_ -and $_ -notmatch '^#' })
    if ($imports.Count -ne 198 -or ($imports -cnotmatch '^__imp__\w+(@\d+)?$')) {
        throw "Invalid Win95 import order file '$path'."
    }
    $imports

    # VC4 copies non-COMDAT runtime code in library extraction order. Select
    # one public symbol per original member without supplying any CD bytes.
    $path = Join-Path $PSScriptRoot "oregon32-exe-runtime.txt"
    $runtime = @(Get-Content -LiteralPath $path | Where-Object { $_ -and $_ -notmatch '^#' })
    if ($runtime.Count -ne 100 -or ($runtime -cnotmatch '^[A-Za-z_?$@0-9.]+$') -or
        @($runtime | Sort-Object -CaseSensitive -Unique).Count -ne $runtime.Count) {
        throw "Invalid Win95 runtime order file '$path'."
    }
    $runtime
}

function Set-Oregon32ExeImportNames {
    param([byte[]]$Image, [int]$Raw, [int]$Rva)

    # Preserve the IAT addresses emitted by LINK. Each physical record has
    # either one descriptor reference or two pointers (lookup and address).
    $records = @{}
    $first = $Raw + 0x6d0
    $end = $Raw + 0x13d0
    $ascii = [Text.Encoding]::ASCII
    foreach ($index in 0..4) {
        $descriptor = $Raw + 20 * $index
        $lookup = $Raw + [BitConverter]::ToInt32($Image, $descriptor) - $Rva
        $address = $Raw + [BitConverter]::ToInt32($Image, $descriptor + 16) - $Rva
        for ($slot = -1; $slot -lt 198; ++$slot) {
            if ($slot -lt 0) {
                $pointers = @($descriptor + 12)
                $hintSize = 0
            } else {
                $pointers = @(($lookup + 4 * $slot), ($address + 4 * $slot))
                $hintSize = 2
            }
            $value = [BitConverter]::ToInt32($Image, $pointers[0])
            if ($value -ne [BitConverter]::ToInt32($Image, $pointers[-1])) {
                throw "Disagreement between VC4 lookup and address tables."
            }
            if ($value -eq 0) { break }
            $start = $Raw + $value - $Rva
            if ($start -lt $first -or $start + $hintSize -ge $end) {
                throw "Unexpected import name location."
            }
            $nameOffset = $start + $hintSize
            $zero = [Array]::IndexOf($Image, [byte]0, $nameOffset, $end - $nameOffset)
            if ($zero -le $nameOffset) { throw "Empty or unterminated import name." }
            $name = $ascii.GetString($Image, $nameOffset, $zero - $nameOffset)
            $length = ($zero - $start + 2) -band (-2)
            $record = New-Object byte[] $length
            [Array]::Copy($Image, $start, $record, 0, $length)
            $records.Add($name, @{ Bytes = $record; Pointers = $pointers })
        }
    }
    $next = $first
    foreach ($name in Get-Content (Join-Path $PSScriptRoot 'oregon32-exe-import-names.txt')) {
        if (-not $name -or $name.StartsWith('#')) { continue }
        $record = $records[$name]
        if (-not $record -or $next + $record.Bytes.Length -gt $end) {
            throw "Missing, repeated or misplaced Win95 import '$name'."
        }
        $record.Bytes.CopyTo($Image, $next)
        foreach ($pointer in $record.Pointers) {
            [BitConverter]::GetBytes([int]($Rva + $next - $Raw)).CopyTo($Image, $pointer)
        }
        $next += $record.Bytes.Length
        $records.Remove($name)
    }
    if ($next -ne $end -or $records.Count) { throw "Incomplete Win95 import layout." }
}

function New-Oregon32ExeImage {
    param([string]$LinkedPath, [string]$OutputPath)

    # This derived image retains the generated code, data and relocations.
    # Only the import strings and the three historical dates are restored.
    $image = [IO.File]::ReadAllBytes($LinkedPath)
    $pe = [BitConverter]::ToInt32($image, 0x3c)
    if ([BitConverter]::ToInt32($image, $pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($image, $pe + 24) -ne 0x10b -or
        [BitConverter]::ToUInt16($image, $pe + 6) -ne 6 -or
        ([BitConverter]::ToUInt16($image, $pe + 22) -band 0x2000)) {
        throw "Expected a six-section PE32 EXE."
    }
    $exports = [BitConverter]::ToInt32($image, $pe + 24 + 96)
    $sections = $pe + 24 + [BitConverter]::ToUInt16($image, $pe + 20)
    $names = '.text', '.rdata', '.data', '.idata', '.rsrc', '.reloc'
    [BitConverter]::GetBytes(828741180).CopyTo($image, $pe + 8)
    for ($i = 0; $i -lt 6; ++$i) {
        $entry = $sections + 40 * $i
        $name = [Text.Encoding]::ASCII.GetString($image, $entry, 8).TrimEnd([char]0)
        $rva = [BitConverter]::ToInt32($image, $entry + 12)
        $size = [BitConverter]::ToInt32($image, $entry + 16)
        $raw = [BitConverter]::ToInt32($image, $entry + 20)
        if ($names[$i] -cne $name -or $raw + $size -gt $image.Length) {
            throw "Unexpected VC4 section '$name'."
        }
        switch ($name) {
            '.rdata' {
                if ($exports -lt $rva -or $exports + 40 -gt $rva + $size) {
                    throw "Missing OREGON export directory."
                }
                [BitConverter]::GetBytes(828741179).CopyTo($image, $raw + $exports - $rva + 4)
            }
            '.idata' {
                if ($size -ne 0x1400) { throw "Unexpected VC4 import size." }
                Set-Oregon32ExeImportNames $image $raw $rva
            }
            '.rsrc' { Set-Oregon32ResourceTime $image $raw $raw 828741161 ($raw + $size) }
        }
    }
    [IO.File]::WriteAllBytes($OutputPath, $image)
}
