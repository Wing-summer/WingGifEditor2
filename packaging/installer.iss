[Setup]
@SETUP_DIRECTIVES@
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "chinesesimplified"; MessagesFile: "@PAYLOAD@\installer\ChineseSimplified.isl"

[Files]
Source: "@PAYLOAD@\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "installer\*,*.pdb"

@INSTALLATION_SECTIONS@
