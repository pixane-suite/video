; Pixane Video — © 2026 Georges Christophe (chrypox).
; Installateur de Pixane Video (Inno Setup 7, gratuit : https://jrsoftware.org/isdl.php), même présentation que
; celui de Pixane Photo (D:\retouche-ia\installateur\Pixane.iss).
; Compilé par construire-installateur.cmd, qui prépare d'abord les fichiers dans publication\Pixane Video
; (installateur\preparer.py) et donne la version (lue dans CMakeLists.txt).
; Une nouvelle version = un nouveau Pixane-Video-Setup-x.y.z-64bits.exe : lancé sur un PC où Pixane Video est déjà
; installé, il le met à jour (même AppId ci-dessous, à NE JAMAIS changer). Réglages (registre) et dossiers de travail
; ne sont pas touchés.
; Pages : langue, accueil, licence, dossier, options (icône, fichiers .pixvid, taille de l'interface), installation.
; Rien n'est téléchargé : tout est dans l'installateur.
; Désinstallation : propose de supprimer aussi les réglages et le dossier de travail (non par défaut) ; les projets
; et les vidéos exportées ne sont jamais touchés.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

; ESSAIS SUR LE PC DE CHRISTOPHE : compiler avec /DEssai (identifiant, nom, raccourcis et clé de registre à part),
; comme pour Pixane Photo : un essai fait avec le vrai AppId puis désinstallé effacerait l'inscription de la vraie
; installation. Un essai n'associe jamais les .pixvid.
[Setup]
#ifdef Essai
#define NomRaccourci "Pixane Video essai"
AppId={{0AC52C14-44F5-4A83-ACAB-550022E087C2}
#define CleDesinst "Software\Microsoft\Windows\CurrentVersion\Uninstall\{0AC52C14-44F5-4A83-ACAB-550022E087C2}_is1"
AppName=Pixane Video essai
#define CleReglages "Software\Pixane\Pixane Video-essais"
#else
#define NomRaccourci "Pixane Video"
AppId={{D6D96532-2AA7-496C-BD94-E5C0C1F19C2D}
#define CleDesinst "Software\Microsoft\Windows\CurrentVersion\Uninstall\{D6D96532-2AA7-496C-BD94-E5C0C1F19C2D}_is1"
AppName=Pixane Video
#define CleReglages "Software\Pixane\Pixane Video"
#endif
AppVersion={#AppVersion}
AppVerName=Pixane Video {#AppVersion}
AppPublisher=chrypox
AppCopyright=© 2026 Georges Christophe (chrypox)
ShowLanguageDialog=yes
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Installation de Pixane Video
; Program Files\Pixane\Pixane Video (le dossier Pixane réunit la Suite Pixane) ; une mise à jour garde le dossier choisi
#ifdef Essai
DefaultDirName={autopf}\Pixane\Pixane Video essai
DefaultGroupName=Pixane essai
#else
DefaultDirName={autopf}\Pixane\Pixane Video
DefaultGroupName=Pixane
#endif
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
DisableDirPage=no
OutputDir=..\publication\installateur
#ifdef Essai
OutputBaseFilename=Pixane-Video-Setup-{#AppVersion}-64bits-ESSAI
UninstallDisplayName=Pixane Video essai
#else
OutputBaseFilename=Pixane-Video-Setup-{#AppVersion}-64bits
UninstallDisplayName=Pixane Video
#endif
SetupIconFile=..\ressources\pixane-video.ico
UninstallDisplayIcon={app}\pixane-video.ico
WizardStyle=modern
; Présentation : bande bleu nuit à gauche des pages d'accueil et de fin (logo, nom, petite capture), bandeau bleu nuit
; en haut des autres pages (voir [Code]). Images fabriquées par images\fabrique_images.py, une par réglage d'affichage
; (100 % à 250 %) ; Setup prend la mieux adaptée. Capture anglaise chargée dans [Code].
DisableWelcomePage=no
WizardImageFile=images\accueil-fr-202x386.png,images\accueil-fr-269x515.png,images\accueil-fr-336x643.png,images\accueil-fr-403x772.png,images\accueil-fr-430x824.png,images\accueil-fr-534x1022.png
WizardSmallImageFile=images\logo-58.png,images\logo-77.png,images\logo-97.png,images\logo-116.png,images\logo-124.png,images\logo-143.png,images\logo-159.png
Compression=lzma2/max
; journal de l'installation dans %TEMP% (Setup Log …txt), repris par Aide > Préparer un rapport pour l'auteur
SetupLogging=yes
SolidCompression=yes
SetupArchitecture=x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; Par défaut pour l'utilisateur seulement (sans droits administrateur), avec le choix « pour tous les utilisateurs ».
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
UsedUserAreasWarning=no
; force : un programme qui ne se ferme pas tout seul (console comme pixane-mcp.exe) est fermé de force ; sinon, en
; mise à jour silencieuse, l'installation abandonnait sans rien dire
CloseApplications=force
RestartApplications=no
ChangesAssociations=yes

[Languages]
; Page de licence (Licence Pixane 1.3) : le texte français fait foi, l'anglais est une traduction de courtoisie.
Name: "french"; MessagesFile: "compiler:Languages\French.isl"; LicenseFile: "..\LICENSE"
Name: "english"; MessagesFile: "compiler:Default.isl"; LicenseFile: "..\LICENSE.en.txt"

[CustomMessages]
french.DossierProtege=Windows n'autorise pas Pixane Video à écrire dans « %1 » : c'est un dossier protégé (comme Program Files), et l'installation se fait « pour moi seulement », sans droits administrateur.%n%nChoisissez un autre dossier, par exemple :%n%2%n%nou relancez l'installateur et choisissez « Installer pour tous les utilisateurs ».
french.CreerIcone=Créer une icône sur le Bureau
french.Associer=Ouvrir les projets (.pixvid) et les packs (.pixpack) avec Pixane Video
french.TailleInterface=Taille de l'interface (modifiable ensuite dans Affichage > Taille de l'interface ; ce choix ne remplace pas celui déjà fait dans Pixane Video) :
french.Taille100=Normale (100 %)
french.Taille85=Compacte (85 %, pour les petits écrans)
french.Taille125=Grande (125 %)
french.Taille150=Très grande (150 %, pour les écrans 4K)
french.TypeProjet=Projet Pixane Video
french.TypePack=Pack Pixane
french.GroupeIA=Intelligence artificielle (modifiable ensuite dans Édition > Préférences) :
french.ModeleIA=Télécharger le modèle des sous-titres automatiques (Whisper, 548 Mo, licence MIT, depuis Hugging Face)
french.ModeleDetourage=Télécharger le modèle du détourage des personnes (MODNet, 25 Mo, licence Apache 2.0, depuis Hugging Face)
french.ModeleVoix=Télécharger le modèle qui sépare la voix et la musique (HT-Demucs, 166 Mo, licence MIT, depuis Hugging Face)
french.ModeleTexte=Télécharger les modèles pour enlever un texte d'une vidéo (PP-OCRv4 et LaMa, 213 Mo, licence Apache 2.0)
french.ModeleSuivi=Télécharger le modèle qui suit un élément en mouvement, pour l'enlever (SAM 2.1, 165 Mo, licence Apache 2.0, depuis Hugging Face)
french.MoteurIA=Installer le moteur IA de la Suite Pixane au premier démarrage, pour redessiner net le décor inventé et finir l'effacement d'un texte ou d'un élément (ComfyUI, Flux Fill et l'IA vidéo Wan VACE, environ 30 Go depuis GitHub et Hugging Face ; Flux Fill et l'accélérateur CausVid : licences non commerciales ; déjà installé par Pixane Photo : seul ce qui manque est ajouté)
french.AssistantIA=Brancher Pixane Video aux assistants IA installés sur ce PC (Claude Code, Claude Desktop, Codex, Gemini CLI, LM Studio) : on peut alors lui demander le montage en quelques mots. Rien n'est téléchargé ; sans assistant installé, rien ne se passe.
french.BranchementAssistants=Branchement aux assistants IA…
french.EchecModele=Un modèle d'intelligence artificielle n'a pas pu être téléchargé :%n%1%n%nL'installation continue ; il pourra être téléchargé plus tard dans Édition > Préférences.
french.DesinstReglages=Supprimer aussi les réglages de Pixane Video (langue, dossiers choisis, projets récents…), son dossier de travail et ses sauvegardes automatiques ?%n%nTes projets et tes vidéos exportées ne sont pas touchés.%n%nNon : les réglages resserviront si tu réinstalles Pixane Video.
english.DossierProtege=Windows does not allow Pixane Video to write to "%1": it is a protected folder (like Program Files), and the installation is "for me only", without administrator rights.%n%nChoose another folder, for example:%n%2%n%nor run the installer again and choose "Install for all users".
english.CreerIcone=Create a desktop icon
english.Associer=Open projects (.pixvid) and packs (.pixpack) with Pixane Video
english.TailleInterface=Interface size (can be changed later in View > Interface size; this choice does not replace one already made in Pixane Video):
english.Taille100=Normal (100 %)
english.Taille85=Compact (85 %, for small screens)
english.Taille125=Large (125 %)
english.Taille150=Very large (150 %, for 4K screens)
english.TypeProjet=Pixane Video project
english.TypePack=Pixane pack
english.GroupeIA=Artificial intelligence (can be changed later in Edit > Preferences):
english.ModeleIA=Download the automatic subtitles model (Whisper, 548 MB, MIT licence, from Hugging Face)
english.ModeleDetourage=Download the person cutout model (MODNet, 25 MB, Apache 2.0 licence, from Hugging Face)
english.ModeleVoix=Download the model that separates voice and music (HT-Demucs, 166 MB, MIT licence, from Hugging Face)
english.ModeleTexte=Download the models to remove a text from a video (PP-OCRv4 and LaMa, 213 MB, Apache 2.0 licence)
english.ModeleSuivi=Download the model that tracks a moving object, to remove it (SAM 2.1, 165 MB, Apache 2.0 licence, from Hugging Face)
english.MoteurIA=Install the Pixane Suite AI engine at first start, to redraw the invented background sharply and finish erasing a text or an object (ComfyUI, Flux Fill and the Wan VACE video AI, about 30 GB from GitHub and Hugging Face; Flux Fill and the CausVid accelerator: non-commercial licences; already installed by Pixane Photo: only what is missing is added)
english.AssistantIA=Connect Pixane Video to the AI assistants installed on this PC (Claude Code, Claude Desktop, Codex, Gemini CLI, LM Studio): you can then ask it for the edit in a few words. Nothing is downloaded; with no assistant installed, nothing happens.
english.BranchementAssistants=Connecting to AI assistants…
english.EchecModele=An artificial intelligence model could not be downloaded:%n%1%n%nInstallation continues; it can be downloaded later in Edit > Preferences.
english.DesinstReglages=Also delete Pixane Video's settings (language, chosen folders, recent projects…), its work folder and its automatic backups?%n%nYour projects and exported videos are not touched.%n%nNo: the settings will be reused if you reinstall Pixane Video.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreerIcone}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
#ifndef Essai
Name: "associer"; Description: "{cm:Associer}"; GroupDescription: "{cm:AdditionalIcons}"
#endif
Name: "taille100"; Description: "{cm:Taille100}"; GroupDescription: "{cm:TailleInterface}"; Flags: exclusive
Name: "taille85"; Description: "{cm:Taille85}"; GroupDescription: "{cm:TailleInterface}"; Flags: exclusive unchecked
Name: "taille125"; Description: "{cm:Taille125}"; GroupDescription: "{cm:TailleInterface}"; Flags: exclusive unchecked
Name: "taille150"; Description: "{cm:Taille150}"; GroupDescription: "{cm:TailleInterface}"; Flags: exclusive unchecked
Name: "modeleia"; Description: "{cm:ModeleIA}"; GroupDescription: "{cm:GroupeIA}"; Flags: unchecked
Name: "modeledetourage"; Description: "{cm:ModeleDetourage}"; GroupDescription: "{cm:GroupeIA}"; Flags: unchecked
Name: "modelevoix"; Description: "{cm:ModeleVoix}"; GroupDescription: "{cm:GroupeIA}"; Flags: unchecked
Name: "modeletexte"; Description: "{cm:ModeleTexte}"; GroupDescription: "{cm:GroupeIA}"; Flags: unchecked
Name: "modelesuivi"; Description: "{cm:ModeleSuivi}"; GroupDescription: "{cm:GroupeIA}"; Flags: unchecked
Name: "moteuria"; Description: "{cm:MoteurIA}"; GroupDescription: "{cm:GroupeIA}"; Flags: unchecked
#ifndef Essai
; jamais dans la copie d'essai : elle inscrirait son propre chemin dans les vrais réglages de Claude
Name: "assistantia"; Description: "{cm:AssistantIA}"; GroupDescription: "{cm:GroupeIA}"
#endif

[InstallDelete]
; Mise à jour : les bibliothèques de l'ancienne version sont retirées avant de copier la nouvelle (les noms des DLL
; changent d'une version de FFmpeg ou de Qt à l'autre : aucune ne doit rester).
Type: files; Name: "{app}\*.dll"
Type: filesandordirs; Name: "{app}\lib"
Type: filesandordirs; Name: "{app}\share"
Type: filesandordirs; Name: "{app}\generic"
Type: filesandordirs; Name: "{app}\iconengines"
Type: filesandordirs; Name: "{app}\imageformats"
Type: filesandordirs; Name: "{app}\networkinformation"
Type: filesandordirs; Name: "{app}\platforms"
Type: filesandordirs; Name: "{app}\styles"
Type: filesandordirs; Name: "{app}\tls"
Type: filesandordirs; Name: "{app}\translations"
Type: filesandordirs; Name: "{app}\licences"
Type: filesandordirs; Name: "{app}\docs"

[Files]
; Seulement le programme et ses bibliothèques (préparés par preparer.py) : aucun réglage, projet ni vidéo.
Source: "..\publication\Pixane Video\*"; DestDir: "{app}"; Excludes: "*.pixvid,*.log,*.pdb,*.ilk"; Flags: ignoreversion recursesubdirs createallsubdirs
; Images de l'accueil en anglais : seulement pour l'installateur, jamais copiées sur le PC.
Source: "images\accueil-en-*.png"; Flags: dontcopy

[Registry]
; Langue choisie dans l'installateur = langue de Pixane Video (modifiable ensuite dans Affichage > Langue).
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "langue"; ValueData: "fr"; Languages: french; Check: not MiseAJour
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "langue"; ValueData: "en"; Languages: english; Check: not MiseAJour
; Option « Taille de l'interface » : seulement si Pixane Video n'en a pas déjà une (choisie dans Affichage).
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "echelle_interface"; ValueData: "100"; Flags: createvalueifdoesntexist; Tasks: taille100
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "echelle_interface"; ValueData: "85"; Flags: createvalueifdoesntexist; Tasks: taille85
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "echelle_interface"; ValueData: "125"; Flags: createvalueifdoesntexist; Tasks: taille125
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "echelle_interface"; ValueData: "150"; Flags: createvalueifdoesntexist; Tasks: taille150
; Fichiers .pixvid ouverts par Pixane Video (seulement si la case est cochée ; jamais par un essai). Identifiant à
; part, « Pixane.Video.Projet » : Pixane Photo utilise « Pixane.Projet » pour ses .piximg (les deux ne se gênent pas).
; Moteur IA de la Suite : demandé au premier démarrage (Pixane Video ouvre alors « Installer le moteur IA », licence
; Flux à accepter) ; pas de lancement pendant l'installation
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: dword; ValueName: "moteur_a_installer"; ValueData: "1"; Tasks: moteuria; Check: not MiseAJour
#ifndef Essai
Root: HKA; Subkey: "Software\Classes\.pixvid"; ValueType: string; ValueName: ""; ValueData: "Pixane.Video.Projet"; Flags: uninsdeletevalue; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Video.Projet"; ValueType: string; ValueName: ""; ValueData: "{cm:TypeProjet}"; Flags: uninsdeletekey; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Video.Projet\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\pixane-video.ico"; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Video.Projet\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\Pixane Video.exe"" ""%1"""; Tasks: associer
Root: HKA; Subkey: "Software\Classes\.pixpack"; ValueType: string; ValueName: ""; ValueData: "Pixane.Video.Pack"; Flags: uninsdeletevalue; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Video.Pack"; ValueType: string; ValueName: ""; ValueData: "{cm:TypePack}"; Flags: uninsdeletekey; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Video.Pack\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\pixane-video.ico"; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Video.Pack\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\Pixane Video.exe"" ""%1"""; Tasks: associer
#endif

[Icons]
Name: "{autoprograms}\{#NomRaccourci}"; Filename: "{app}\Pixane Video.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\{#NomRaccourci}"; Filename: "{app}\Pixane Video.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
; Case « Brancher aux assistants IA » : Pixane Video s'inscrit lui-même (sans fenêtre), puis la case des Préférences est cochée.
#ifndef Essai
Filename: "{app}\Pixane Video.exe"; Parameters: "/brancher-assistants"; WorkingDir: "{app}"; StatusMsg: "{cm:BranchementAssistants}"; Tasks: assistantia; Check: not MiseAJour; Flags: runhidden waituntilterminated runasoriginaluser
#endif
Filename: "{app}\Pixane Video.exe"; WorkingDir: "{app}"; Description: "{cm:LaunchProgram,Pixane Video}"; Flags: nowait postinstall skipifsilent runasoriginaluser
; Mise à jour lancée par Pixane Video (« Télécharger et installer », /MISEAJOUR, sans questions) : il se rouvre.
Filename: "{app}\Pixane Video.exe"; WorkingDir: "{app}"; Check: MiseAJour; Flags: nowait runasoriginaluser

[Code]
const
  { Couleurs au format Inno Setup ($BBGGRR). }
  BannerColor = $33241D;      { bleu nuit de la Suite Pixane, RGB 29, 36, 51 }
  BannerLineColor = $FF7C4F;  { bleu du logo de Pixane Video, RGB 79, 124, 255 }
  BannerTextColor = $EBD7C8;  { bleu très clair, RGB 200, 215, 235 }

const
  { modèles d'IA (rangés dans le dossier commun de la Suite Pixane) : 0 = Whisper (sous-titres), 1 = MODNet (détourage),
    2 = HT-Demucs (voix / musique), 3 et 4 = PP-OCRv4 det et LaMa (enlever un texte, une seule case), 5 à 8 = SAM 2.1
    (suivre un élément, une seule case) }
  NombreModeles = 9;

var
  SupprimerReglages: Boolean;
  PageTelechargement: TDownloadWizardPage;
  ModeleTelecharge: array[0..8] of Boolean;

{ /MISEAJOUR : mise à jour lancée par Pixane Video lui-même (Aide > Rechercher une mise à jour > Télécharger et
  installer), sans questions (/SILENT). La langue choisie depuis n'est pas remise, aucun modèle n'est téléchargé, et
  Pixane Video se rouvre à la fin. }
function MiseAJour: Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/MISEAJOUR') = 0 then
      Result := True;
end;

{ ---------------------------------------------------------------- présentation (comme Pixane Photo) }
procedure StyleBanner(Panel: TPanel; Bevel: TBevel; Logo: TBitmapImage; Title, Description: TNewStaticText);
var
  Name: TNewStaticText;
  Line: TPanel;
  Margin, TextLeft, LineHeight: Integer;
begin
  Margin := ScaleX(16);
  LineHeight := ScaleY(3);
  Panel.ParentBackground := False;
  Panel.Color := BannerColor;
  Bevel.Visible := False;

  Line := TPanel.Create(Panel);
  Line.Parent := Panel;
  Line.BevelOuter := bvNone;
  Line.ParentBackground := False;
  Line.Color := BannerLineColor;
  Line.Height := LineHeight;
  Line.Align := alBottom;

  Logo.BackColor := BannerColor;
  Logo.Left := Margin;
  Logo.Top := (Panel.Height - LineHeight - Logo.Height) div 2;

  Name := TNewStaticText.Create(Panel);
  Name.Parent := Panel;
  Name.Caption := 'Pixane Video';
  Name.AutoSize := True;
  Name.Font.Style := [fsBold];
  Name.Font.Size := 13;
  Name.Font.Color := BannerLineColor;
  Name.Color := BannerColor;
  Name.Left := Panel.Width - Name.Width - Margin - ScaleX(4);
  Name.Top := (Panel.Height - LineHeight - Name.Height) div 2;
  Name.Anchors := [akTop, akRight];

  TextLeft := Logo.Left + Logo.Width + ScaleX(14);
  Title.Left := TextLeft;
  Title.Width := Name.Left - TextLeft - Margin;
  Title.Color := BannerColor;
  Title.Font.Color := clWhite;
  Description.Left := TextLeft;
  Description.Width := Name.Left - TextLeft - Margin;
  Description.Color := BannerColor;
  Description.Font.Color := BannerTextColor;
end;

procedure LoadEnglishWelcomeImage;
var
  Sizes: TArrayOfString;
  I, Width: Integer;
  FileName: String;
begin
  Sizes := ['202x386', '269x515', '336x643', '403x772', '430x824', '534x1022'];
  FileName := Sizes[GetArrayLength(Sizes) - 1];
  for I := 0 to GetArrayLength(Sizes) - 1 do
  begin
    Width := StrToInt(Copy(Sizes[I], 1, Pos('x', Sizes[I]) - 1));
    if Width >= WizardForm.WizardBitmapImage.Width then
    begin
      FileName := Sizes[I];
      Break;
    end;
  end;
  FileName := 'accueil-en-' + FileName + '.png';
  ExtractTemporaryFile(FileName);
  WizardForm.WizardBitmapImage.PngImage.LoadFromFile(ExpandConstant('{tmp}\' + FileName));
  WizardForm.WizardBitmapImage2.PngImage.LoadFromFile(ExpandConstant('{tmp}\' + FileName));
end;

{ ---------------------------------------------------------------- dossier inscriptible ?
  Sans droits administrateur, Windows refuse d'écrire dans un dossier protégé (C:\Program Files, mais aussi
  D:\Program Files, la racine d'un disque…). On essaie d'écrire un petit fichier dans le dossier choisi, ou dans le
  plus proche dossier qui existe déjà (même vérification que Pixane Photo). }
function DossierInscriptible(Dossier: String): Boolean;
var
  Essai: String;
begin
  Dossier := RemoveBackslashUnlessRoot(Dossier);
  while not DirExists(Dossier) do
  begin
    if Length(ExtractFilePath(Dossier)) >= Length(Dossier) then Break;
    Dossier := RemoveBackslashUnlessRoot(ExtractFilePath(Dossier));
  end;
  Essai := AddBackslash(Dossier) + 'pixane-essai-ecriture.tmp';
  Result := SaveStringToFile(Essai, 'essai', False);
  if Result then DeleteFile(Essai);
end;

procedure InfosModele(I: Integer; var Tache, Url, Nom, Empreinte: String; var Taille: Int64);
begin
  if I = 0 then
  begin
    Tache := 'modeleia';
    Url := 'https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin';
    Nom := 'ggml-large-v3-turbo-q5_0.bin';
    Empreinte := '394221709cd5ad1f40c46e6031ca61bce88931e6e088c188294c6d5a55ffa7e2';
    Taille := 574041195;
  end else if I = 1 then
  begin
    Tache := 'modeledetourage';
    Url := 'https://huggingface.co/Xenova/modnet/resolve/main/onnx/model.onnx';
    Nom := 'modnet.onnx';
    Empreinte := '07c308cf0fc7e6e8b2065a12ed7fc07e1de8febb7dc7839d7b7f15dd66584df9';
    Taille := 25888640;
  end else if I = 3 then
  begin
    Tache := 'modeletexte';
    Url := 'https://huggingface.co/SWHL/RapidOCR/resolve/main/PP-OCRv4/ch_PP-OCRv4_det_infer.onnx';
    Nom := 'pp-ocrv4-det.onnx';
    Empreinte := 'd2a7720d45a54257208b1e13e36a8479894cb74155a5efe29462512d42f49da9';
    Taille := 4745517;
  end else if I = 4 then
  begin
    Tache := 'modeletexte';
    Url := 'https://github.com/pixane-suite/video/releases/download/modeles-ia/lama-pixane.onnx';
    Nom := 'lama-pixane.onnx';
    Empreinte := '7a89f9a4dccccc56ea7facb06416a4b51609f853cc4f5e1d8ffa14649e545098';
    Taille := 208153167;
  end else if I >= 5 then
  begin
    { SAM 2.1 : quatre fichiers, version précise du dépôt }
    Tache := 'modelesuivi';
    Url := 'https://huggingface.co/jax-image-tools/sam21-tiny-video-onnx/resolve/3cb090d9d0b4c897281fdcac7765c0f3a888c49f/';
    if I = 5 then
    begin
      Url := Url + 'vision_encoder.onnx';
      Nom := 'suivi-vision.onnx';
      Empreinte := '98311f41182f40c57cac2522180fff34b53931ce981412ddd8643ec27fb830e3';
      Taille := 109497134;
    end else if I = 6 then
    begin
      Url := Url + 'memory_attention.onnx';
      Nom := 'suivi-attention.onnx';
      Empreinte := 'afd5045a8fe48628d4da49a82b77351a43f7554f1f101a5052ab74aae69e3737';
      Taille := 32364264;
    end else if I = 7 then
    begin
      Url := Url + 'mask_decoder.onnx';
      Nom := 'suivi-decodeur.onnx';
      Empreinte := '6e75023b52586314ab1dcf5a49fb9731a983ffe2b7b2a419bd42cd2b2e77effa';
      Taille := 17800545;
    end else begin
      Url := Url + 'memory_encoder.onnx';
      Nom := 'suivi-memoire.onnx';
      Empreinte := '3a97e8ba25180b39e938ab52a0c4d085007b25f3e919f5672d4ecbcdd2ab9ee3';
      Taille := 5586836;
    end;
  end else begin
    Tache := 'modelevoix';
    Url := 'https://huggingface.co/StemSplitio/htdemucs-onnx/resolve/main/htdemucs_fp16weights.onnx';
    Nom := 'htdemucs.onnx';
    Empreinte := 'd05c269d0178d2a72ad484b10b11dd370193fc923201c3b27a99f848745db70a';
    Taille := 165612636;
  end;
end;

function CheminModele(Nom: String): String;
begin
  Result := ExpandConstant('{localappdata}\Pixane\modeles\') + Nom;
end;

function ModeleDejaLa(Nom: String; Attendue: Int64): Boolean;
var
  Taille: Int64;
begin
  Result := FileSize64(CheminModele(Nom), Taille) and (Taille = Attendue);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  I: Integer;
  Tache, Url, Nom, Empreinte: String;
  Taille: Int64;
begin
  Result := True;
  { cases des modèles d'IA cochées : téléchargement juste avant l'installation (empreinte vérifiée) ; un échec
    n'arrête pas l'installation (boutons dans les Préférences) }
  if CurPageID = wpReady then
    for I := 0 to NombreModeles - 1 do
    begin
      InfosModele(I, Tache, Url, Nom, Empreinte, Taille);
      if WizardIsTaskSelected(Tache) and not MiseAJour and not ModeleDejaLa(Nom, Taille) then
      begin
        PageTelechargement.Clear;
        PageTelechargement.Add(Url, Nom, Empreinte);
        PageTelechargement.Show;
        try
          try
            PageTelechargement.Download;
            ModeleTelecharge[I] := True;
          except
            if not PageTelechargement.AbortedByUser then
              MsgBox(FmtMessage(CustomMessage('EchecModele'), [GetExceptionMessage]), mbError, MB_OK);
          end;
        finally
          PageTelechargement.Hide;
        end;
      end;
    end;
  if (CurPageID = wpSelectDir) and not IsAdminInstallMode and not DossierInscriptible(WizardDirValue) then
  begin
    MsgBox(FmtMessage(CustomMessage('DossierProtege'), [WizardDirValue,
      ExpandConstant('{autopf}\Pixane\Pixane Video')]), mbError, MB_OK);
    Result := False;
  end;
end;

{ ---------------------------------------------------------------- étapes }
{ Relais de l'assistant IA (pixane-mcp.exe, lancé par Claude Code ou Claude Desktop) : il garde son fichier ouvert et
  bloquait la mise à jour. Arrêté avant l'installation (seulement ceux de ce dossier) ; l'assistant le relance. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
  Dossier: String;
begin
  Result := '';
  Dossier := ExpandConstant('{app}');
  StringChangeEx(Dossier, '''', '''''', True);
  Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
       '-NoProfile -NonInteractive -ExecutionPolicy Bypass -Command "Get-Process pixane-mcp -ErrorAction SilentlyContinue | ' +
       'Where-Object { $_.Path -like ''' + Dossier + '\*'' } | Stop-Process -Force"',
       '', SW_HIDE, ewWaitUntilTerminated, Code);
  Log('Relais de l''assistant IA arrêtés (code ' + IntToStr(Code) + ')');
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  I: Integer;
  Tache, Url, Nom, Empreinte: String;
  Taille: Int64;
begin
  if CurStep = ssPostInstall then
    for I := 0 to NombreModeles - 1 do
      if ModeleTelecharge[I] then
      begin
        InfosModele(I, Tache, Url, Nom, Empreinte, Taille);
        ForceDirectories(ExtractFilePath(CheminModele(Nom)));
        if not CopyFile(ExpandConstant('{tmp}\') + Nom, CheminModele(Nom), False) then
          MsgBox(FmtMessage(CustomMessage('EchecModele'), [CheminModele(Nom)]), mbError, MB_OK);
      end;
end;

procedure InitializeWizard;
begin
  PageTelechargement := CreateDownloadPage(SetupMessage(msgWizardPreparing), SetupMessage(msgPreparingDesc), nil);
  StyleBanner(WizardForm.MainPanel, WizardForm.Bevel1, WizardForm.WizardSmallBitmapImage,
    WizardForm.PageNameLabel, WizardForm.PageDescriptionLabel);
  if ActiveLanguage = 'english' then
    LoadEnglishWelcomeImage;
end;

{ ---------------------------------------------------------------- désinstallation
  Propose (réponse « Non » par défaut) de supprimer les réglages (HKCU\Software\Pixane\Pixane Video seulement : les
  autres logiciels de la Suite Pixane gardent les leurs) et les dossiers de travail et de sauvegarde automatique
  (%LOCALAPPDATA%\Pixane\Pixane Video). Les projets (.pixvid) et les vidéos exportées ne sont jamais touchés. }
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Donnees, Travail: String;
begin
  if (CurUninstallStep = usUninstall) and not UninstallSilent then
    SupprimerReglages := MsgBox(CustomMessage('DesinstReglages'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
  if (CurUninstallStep = usPostUninstall) and SupprimerReglages then
  begin
    { dossier de travail choisi dans les Préférences (s'il a été changé), lu avant d'effacer les réglages }
    if RegQueryStringValue(HKCU, '{#CleReglages}\dossiers', 'travail', Travail) and (Travail <> '') then
    begin
      StringChangeEx(Travail, '/', '\', True);
      DelTree(AddBackslash(Travail) + 'titres', True, True, True);
      DelTree(AddBackslash(Travail) + 'motifs', True, True, True);
      DelTree(AddBackslash(Travail) + 'exports', True, True, True);
      DelTree(AddBackslash(Travail) + 'sous-titres', True, True, True);
      DelTree(AddBackslash(Travail) + 'detourage', True, True, True);
      RemoveDir(Travail);                   { seulement s'il est vide }
    end;
    RegDeleteKeyIncludingSubkeys(HKCU, '{#CleReglages}');
    RegDeleteKeyIfEmpty(HKCU, 'Software\Pixane');
#ifndef Essai
    Donnees := ExpandConstant('{localappdata}\Pixane\Pixane Video');
    DelTree(Donnees, True, True, True);
    RemoveDir(ExpandConstant('{localappdata}\Pixane'));   { seulement s'il est vide (moteur IA, Pixane Photo…) }
#endif
  end;
end;

procedure InitializeUninstallProgressForm;
begin
  StyleBanner(UninstallProgressForm.MainPanel, UninstallProgressForm.Bevel1, UninstallProgressForm.WizardSmallBitmapImage,
    UninstallProgressForm.PageNameLabel, UninstallProgressForm.PageDescriptionLabel);
end;
