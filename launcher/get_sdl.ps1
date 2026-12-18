# Downloads SDL2's Visual C++ development files into the current folder
$version = '2.32.10'
$url = "https://github.com/libsdl-org/SDL/releases/download/release-$version/SDL2-devel-$version-VC.zip"
$zip = Join-Path $env:TEMP "SDL2-devel-$version-VC.zip"
try {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing
    Expand-Archive -Path $zip -DestinationPath (Get-Location).Path -Force
    Remove-Item $zip -ErrorAction SilentlyContinue
    Write-Host "  SDL2 $version is ready."
} catch {
    Write-Host "  Could not download SDL2: $($_.Exception.Message)"
}
