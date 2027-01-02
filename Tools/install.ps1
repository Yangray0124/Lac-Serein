<#
Installs Lac Serein for this Windows account, or brings an installed one up to date. In a PowerShell window:

  irm https://raw.githubusercontent.com/Yangray0124/Lac-Serein/main/Tools/install.ps1 | iex

It takes the newest release from GitHub, checks it, unpacks it to %LOCALAPPDATA%\Programs\LacSerein and puts a shortcut on the desktop.
No administrator is needed and nothing else on the computer changes. Settings, lap records and replays stay when it is run again.
To remove the game, delete that folder and the shortcut.

  -Folder  another place for the game
  -Zip     a LacSerein.zip that is here already, instead of the download
  -Desktop where the shortcut goes
#>
param(
    [string]$Folder = (Join-Path $env:LOCALAPPDATA 'Programs\LacSerein'),
    [string]$Zip = '',
    [string]$Desktop = [Environment]::GetFolderPath('Desktop')
)
# In a function of its own, so that nothing stays behind in the window this was typed into.
function Install-LacSerein([string]$Folder, [string]$Zip, [string]$Desktop) {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue'
    $exe = Join-Path $Folder 'SereinViewer.exe'
    $mark = Join-Path $Folder 'release.txt'
    $fetched = $false

    if (-not [Environment]::Is64BitOperatingSystem) { throw 'The game needs a 64 bit Windows.' }
    if (Test-Path $Folder) {
        # Never take a folder that holds something else.
        if (-not (Test-Path $exe) -and (Get-ChildItem $Folder -Force | Select-Object -First 1)) { throw "$Folder holds other files. Choose another place with -Folder." }
        $running = Get-Process SereinViewer -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }
        if ($running) { throw 'The game is running. Close it first.' }
    }

    $version = 'local'
    $parent = Split-Path $Folder -Parent
    New-Item -ItemType Directory -Force $parent | Out-Null
    if (-not $Zip) {
        [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
        # The newest one comes first. "latest" would leave out test versions.
        $all = Invoke-RestMethod 'https://api.github.com/repos/Yangray0124/Lac-Serein/releases' -Headers @{ 'User-Agent' = 'installer' }
        $release = $all | Where-Object { -not $_.draft -and $_.assets.name -contains 'LacSerein.zip' } | Select-Object -First 1
        if (-not $release) { throw 'No release holds a LacSerein.zip.' }
        $asset = $release.assets | Where-Object { $_.name -eq 'LacSerein.zip' } | Select-Object -First 1
        $version = $release.tag_name
        if ((Test-Path $exe) -and (Test-Path $mark) -and ((Get-Content $mark -TotalCount 1) -eq $version)) {
            Write-Host "Lac Serein $version is installed already, and there is no newer one."
            return
        }
        $need = [double]$asset.size * 3.5
        $free = (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($parent))).AvailableFreeSpace
        if ($free -lt $need) { throw ('Not enough room: {0:n1} GB are needed, {1:n1} GB are free.' -f ($need / 1GB), ($free / 1GB)) }
        $Zip = Join-Path $parent "LacSerein-$version.zip"
        $fetched = $true
        Write-Host ('Downloading Lac Serein {0}, {1:n0} MB' -f $version, ($asset.size / 1MB))
        # Goes on where an earlier try was broken off.
        if (-not (Test-Path $Zip) -or (Get-Item $Zip).Length -ne $asset.size) {
            & "$env:SystemRoot\System32\curl.exe" --location --fail --retry 3 --continue-at - --progress-bar --output $Zip $asset.browser_download_url
            if ($LASTEXITCODE) { throw "The download failed ($LASTEXITCODE). Run the same line again to go on." }
        }
        $wrong = (Get-Item $Zip).Length -ne $asset.size
        if (-not $wrong -and $asset.digest -like 'sha256:*') { $wrong = (Get-FileHash $Zip -Algorithm SHA256).Hash -ne $asset.digest.Substring(7) }
        if ($wrong) { Remove-Item $Zip; throw 'The download is damaged. Run the same line again.' }
    }

    Write-Host 'Unpacking'
    $new = "$Folder.new"
    $old = "$Folder.old"
    foreach ($left in $new, $old) { if (Test-Path $left) { Remove-Item $left -Recurse -Force } }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::ExtractToDirectory((Resolve-Path $Zip).Path, $new)
    $fresh = Join-Path $new 'LacSerein'
    if (-not (Test-Path (Join-Path $fresh 'SereinViewer.exe'))) { Remove-Item $new -Recurse -Force; throw 'This zip does not hold the game.' }
    Set-Content (Join-Path $fresh 'release.txt') $version -Encoding ascii
    if (Test-Path $Folder) {
        # Settings, records, replays and whatever else the release does not bring along belong to the player.
        Get-ChildItem $Folder -Force | Where-Object { -not (Test-Path (Join-Path $fresh $_.Name)) } | ForEach-Object { Copy-Item $_.FullName $fresh -Recurse -Force }
        # The old one goes only when the new one stands in its place.
        Rename-Item $Folder (Split-Path $old -Leaf)
    }
    try { Move-Item $fresh $Folder }
    catch {
        if ((Test-Path $old) -and -not (Test-Path $Folder)) { Rename-Item $old (Split-Path $Folder -Leaf) }
        throw
    }
    foreach ($left in $new, $old) { if (Test-Path $left) { Remove-Item $left -Recurse -Force } }
    if ($fetched) { Remove-Item $Zip }

    $link = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $Desktop 'Lac Serein.lnk'))
    $link.TargetPath = $exe
    $link.Arguments = 'dx12 fullscreen'
    $link.WorkingDirectory = $Folder
    $link.Description = 'Lac Serein'
    $link.Save()
    Write-Host "Done. Lac Serein $version is in $Folder, and its shortcut is on the desktop. The first start takes a minute or two."
}
Install-LacSerein $Folder $Zip $Desktop
