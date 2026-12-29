# Separate reference measurement. A media signature does not authenticate
# the publisher of an embedded component. Never use this output to approve
# executable code, modify certificate stores, or publish any component.
function Test-InchikiComponent([string]$MediaPath, [string]$Machine, [string]$Key, [string]$Identity,
    [switch]$CompareRevocation, [switch]$FilePolicy) {
    if (!('InchikiReadOnlyMsi' -as [type])) {
        Add-Type -Path (Join-Path $PSScriptRoot 'ReadOnlyMsi.cs')
    }
    $length, $expected = $Identity.Split(' ')
    [byte[]]$bytes = [InchikiReadOnlyMsi]::Read($MediaPath, $Key, [int]$length)
    try {
        $hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
        if ($expected -cne $hash) { throw 'Independent MSI stream digest mismatch' }
        $result = Get-InchikiMemorySignature $bytes 'dll'
        $measurement = Get-InchikiImageIntegrity $bytes -CompareRevocation:$CompareRevocation
        Write-InchikiIntegrity "$Machine-$Key" $measurement
        if ($measurement.Stage -ceq 'Mismatch' -or ($result.Verified -and
            $measurement.Stage -ceq 'Match' -and $measurement.Certificate -cne $result.Certificate)) {
            throw 'Contradictory component integrity result'
        }
        if ($CompareRevocation) {
            $online = $measurement.Online
            if ($measurement.Stage -cne 'Match' -or !$measurement.Signature -or
                $null -eq $online -or $online.Stage -cne 'Bound' -or
                $online.When -cne $measurement.Stamp.When -or $online.Error -cne 'none') {
                throw 'No independent online comparison of the authenticated timestamp'
            }
            Write-Host "MSI online cpu=$Machine key=$Key at=$($online.When) authority=$($online.Authority) publisher=$($online.Publisher) trust=unassessed executed=False"
            if ($online.Authority -cne 'Valid' -or $online.Publisher -cne 'Valid') {
                Write-Warning "Incomplete or rejected online chain for $Machine $Key"
            }
        }
        if ($FilePolicy) {
            if (!$CompareRevocation -or $measurement.Stage -cne 'Match' -or
                $measurement.Stamp.Stage -cne 'Bound' -or $measurement.Stamp.InTime -ne $true) {
                throw 'No validated file comparison subject'
            }
            Test-InchikiFileSignature $bytes $hash $measurement.Certificate $Machine $Key
        }
        $status = $result.Status
        $kind = $result.Kind
        $valid = $result.Verified
        $certificate = $result.Certificate
        $stamped = $result.Stamped
        $publisher = $result.Publisher
        Write-Host "MSI component cpu=$Machine key=$Key sha256=$hash status=$status type=$kind verified=$valid publisher=$publisher cert_sha256=$certificate timestamp_present=$stamped executed=False"
        if ($env:GITHUB_ACTIONS -eq 'true') {
            Write-Host "::notice title=MSI component::$Machine $Key $status $kind verified=$valid"
        }
        if (!$valid) {
            Write-Warning "No Windows blob signature validation for $Machine $Key"
        }
    } finally {
        [Array]::Clear($bytes, 0, $bytes.Length)
    }
}
