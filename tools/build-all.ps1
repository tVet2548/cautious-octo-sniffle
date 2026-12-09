$ErrorActionPreference = "Stop"

function Invoke-GeodeBuild([string[]]$Arguments) {
    Write-Host "`n> geode build $($Arguments -join ' ')" -ForegroundColor Cyan
    & geode build @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Geode build failed for arguments: $($Arguments -join ' ') (exit $LASTEXITCODE)"
    }
}

# Native Windows target, followed by both Android ABIs.
Invoke-GeodeBuild @()
Invoke-GeodeBuild @("-p", "android64")
Invoke-GeodeBuild @("-p", "android32")

Write-Host "All requested platform builds completed." -ForegroundColor Green
