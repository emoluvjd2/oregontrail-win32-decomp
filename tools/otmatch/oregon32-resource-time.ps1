function Set-Oregon32ResourceTime {
    param([byte[]]$Image, [int]$Root, [int]$Directory, [int]$Timestamp, [int]$End, [int]$Depth = 0)

    # VC4 stamps the type, name and language directories when it converts
    # the .res, before the final link. Only the directory dates change.
    if ($Depth -gt 2 -or $Directory -lt $Root -or $Directory + 16 -gt $End) { throw "Invalid resource directory." }
    [BitConverter]::GetBytes($Timestamp).CopyTo($Image, $Directory + 4)
    $count = [int][BitConverter]::ToUInt16($Image, $Directory + 12) +
             [BitConverter]::ToUInt16($Image, $Directory + 14)
    if ($Directory + 16 + 8 * $count -gt $End) { throw "Truncated resource directory." }
    for ($i = 0; $i -lt $count; ++$i) {
        $child = [BitConverter]::ToInt32($Image, $Directory + 20 + 8 * $i)
        if ($child -lt 0) {
            $offset = $Root + ($child -band 0x7fffffff)
            Set-Oregon32ResourceTime $Image $Root $offset $Timestamp $End ($Depth + 1)
        }
    }
}
