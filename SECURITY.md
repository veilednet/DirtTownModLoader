# Security

Found something that could harm players? Report it privately with
[Report a vulnerability](https://github.com/veilednet/DirtTownModLoader/security/advisories/new). Dont open a public issue.
Say which version, what can happen and how to repeat it.

Only the latest release gets fixes.

## Is my download real

Real downloads are only on the [releases page](https://github.com/veilednet/DirtTownModLoader/releases) and
[Nexus](https://www.nexusmods.com/dirttown/mods/87). GitHub shows a SHA-256 next to each release file. Compare it with

```powershell
Get-FileHash .\file.zip
```

Antivirus programs sometimes flag it because it is an unsigned DLL that hooks into the game. If the hash matches, the
file is the one from this page. If it doesnt match, delete it and report where you got it.
