"""Gardien du moteur IA de la Suite Pixane (ComfyUI) : un seul moteur pour Pixane Photo, Video et Motion.

Lancé par le premier logiciel Pixane qui a besoin du moteur, avec le Python de ComfyUI (bibliothèque standard seule).
Le même fichier est livré par chaque logiciel (Photo : pixane/gardien_moteur.py ; Video : écrit depuis ses ressources).

- Chaque logiciel s'inscrit dans <dossier>/clients (un fichier par programme : numéro et heure de création) et se
  désinscrit en se fermant ; un programme disparu (plantage) est retiré par le gardien.
- Le moteur (port 8189) reste allumé tant qu'un logiciel est inscrit ; il est arrêté quand le dernier part.
- Le moteur est attaché au gardien (travail Windows) : si le gardien est coupé, Windows arrête le moteur aussi.
- Demandes (fichier <dossier>/demande) : « redemarrer » (nouvelle commande, extensions ajoutées) ou « arreter »
  (ComfyUI remplacé : le moteur reste arrêté jusqu'à « redemarrer »).
- Commande du moteur : <dossier>/commande.json (python, dossier, arguments, journal), écrite par les logiciels.
- Puissance : <dossier>/puissance (« auto », « minimum », « normal », « maximum »), écrit par les logiciels, appliqué
  tout de suite, même pendant un calcul (voir NIVEAUX).
- État : <dossier>/etat (« demarrage », « pret », « arrete », « erreur <texte> », « externe »).

Usage : <python de ComfyUI> gardien_moteur.py <dossier d'échange> [<nom d'essai>]
(essais : un nom à part donne un autre verrou ; le port peut être donné par « port » dans commande.json)
"""
from __future__ import annotations

import ctypes
import json
import os
import socket
import struct
import subprocess
import sys
import threading
import time
import urllib.request
from ctypes import wintypes
from pathlib import Path

VERSION = 2
# Puissance laissée au moteur : part du processeur au plus (%), priorité Windows, (marche, pause) de la carte graphique en
# secondes. Les pauses arrêtent le moteur quelques centièmes de seconde, sans droits d'administrateur : essai du
# 12/12/2026 sur une RTX 3060 Ti, carte de 99 à 40 %, 177 à 118 W, deux fois plus lent.
NIVEAUX = {"minimum": (40, 0x4000, (0.06, 0.14)),          # BELOW_NORMAL_PRIORITY_CLASS
           "normal": (0, 0x4000, None),
           "maximum": (0, 0x0020, None)}                    # NORMAL_PRIORITY_CLASS
RESERVE_MINIMUM = "1.5"        # Go de mémoire graphique laissés aux autres logiciels en « minimum »
PORT = 8189
ATTENTE_SANS_CLIENT = 5.0      # secondes sans logiciel inscrit avant d'arrêter le moteur
k32 = ctypes.WinDLL("kernel32", use_last_error=True)
k32.CreateMutexW.restype = wintypes.HANDLE
k32.CreateJobObjectW.restype = wintypes.HANDLE
k32.OpenProcess.restype = wintypes.HANDLE
k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
k32.SetPriorityClass.argtypes = [wintypes.HANDLE, wintypes.DWORD]
k32.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
k32.CloseHandle.argtypes = [wintypes.HANDLE]
k32.TerminateProcess.argtypes = [wintypes.HANDLE, ctypes.c_uint]
k32.GetProcessTimes.argtypes = [wintypes.HANDLE] + [ctypes.POINTER(wintypes.FILETIME)] * 4
k32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
k32.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
k32.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]


class Limites(ctypes.Structure):      # JOBOBJECT_EXTENDED_LIMIT_INFORMATION (64 bits)
    _fields_ = [("a", ctypes.c_int64), ("b", ctypes.c_int64), ("LimitFlags", wintypes.DWORD),
                ("c", ctypes.c_size_t), ("d", ctypes.c_size_t), ("e", wintypes.DWORD), ("f", ctypes.c_size_t),
                ("g", wintypes.DWORD), ("h", wintypes.DWORD), ("io", ctypes.c_uint64 * 6),
                ("i", ctypes.c_size_t), ("j", ctypes.c_size_t), ("k", ctypes.c_size_t), ("l", ctypes.c_size_t)]


def heure_creation(pid: int) -> int | None:
    """Heure de création du programme (100 ns depuis 1601), None s'il ne tourne plus."""
    h = k32.OpenProcess(0x1000, False, pid)   # PROCESS_QUERY_LIMITED_INFORMATION
    if not h:
        return None
    try:
        code = wintypes.DWORD()
        if not k32.GetExitCodeProcess(h, ctypes.byref(code)) or code.value != 259:   # STILL_ACTIVE
            return None
        t = [wintypes.FILETIME() for _ in range(4)]
        if not k32.GetProcessTimes(h, *[ctypes.byref(x) for x in t]):
            return None
        return (t[0].dwHighDateTime << 32) | t[0].dwLowDateTime
    finally:
        k32.CloseHandle(h)


def programme_du_port(port: int) -> int:
    ip = ctypes.WinDLL("iphlpapi")
    taille = wintypes.DWORD(0)
    ip.GetExtendedTcpTable(None, ctypes.byref(taille), False, socket.AF_INET, 3, 0)
    tampon = ctypes.create_string_buffer(taille.value)
    if taille.value == 0 or ip.GetExtendedTcpTable(tampon, ctypes.byref(taille), False, socket.AF_INET, 3, 0) != 0:
        return 0
    for i in range(struct.unpack_from("<I", tampon, 0)[0]):
        _e, _a, port_local, _b, _c, pid = struct.unpack_from("<6I", tampon, 4 + 24 * i)
        if socket.ntohs(port_local & 0xFFFF) == port:
            return pid
    return 0


def repond(port: int) -> bool:
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{port}/system_stats", timeout=2) as r:
            return r.status == 200
    except Exception:
        return False


def parents() -> dict[int, int]:
    """Programme -> programme qui l'a lancé."""
    class Entree(ctypes.Structure):
        _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD), ("pid", wintypes.DWORD),
                    ("tas", ctypes.c_size_t), ("module", wintypes.DWORD), ("fils", wintypes.DWORD),
                    ("parent", wintypes.DWORD), ("priorite", ctypes.c_long), ("drapeaux", wintypes.DWORD),
                    ("nom", ctypes.c_wchar * 260)]
    k32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    inst = k32.CreateToolhelp32Snapshot(0x2, 0)
    res: dict[int, int] = {}
    if not inst or inst == wintypes.HANDLE(-1).value:
        return res
    e = Entree()
    e.dwSize = ctypes.sizeof(Entree)
    ok = k32.Process32FirstW(inst, ctypes.byref(e))
    while ok:
        res[e.pid] = e.parent
        ok = k32.Process32NextW(inst, ctypes.byref(e))
    k32.CloseHandle(inst)
    return res


def chemin_du_programme(pid: int) -> str:
    h = k32.OpenProcess(0x1000, False, pid)
    if not h:
        return ""
    try:
        nom = ctypes.create_unicode_buffer(1024)
        n = wintypes.DWORD(1024)
        return nom.value[:n.value] if k32.QueryFullProcessImageNameW(h, 0, nom, ctypes.byref(n)) else ""
    finally:
        k32.CloseHandle(h)


def orphelin(ecoute: int, dossier_comfy: str) -> list[int]:
    """Moteur de la Suite resté sans le programme qui l'a lancé (logiciel planté) : ses programmes, sinon []."""
    racine = str(Path(dossier_comfy).resolve().parent).lower() + os.sep

    def de_comfy(pid: int) -> bool:
        c = chemin_du_programme(pid)
        return bool(c) and str(Path(c).resolve()).lower().startswith(racine)

    if not de_comfy(ecoute):
        return []
    p = parents()
    tete = p.get(ecoute, 0) if de_comfy(p.get(ecoute, 0)) else ecoute
    pere = p.get(tete, 0)
    if pere and heure_creation(pere) is not None and (heure_creation(pere) or 0) <= (heure_creation(tete) or 0):
        return []                         # son logiciel (ancienne version) tourne encore : on n'y touche pas
    return [ecoute, tete] if tete != ecoute else [ecoute]


def arreter_programme(pid: int) -> None:
    h = k32.OpenProcess(0x0001, False, pid)
    if h:
        k32.TerminateProcess(h, 0)
        k32.CloseHandle(h)


def niveau_puissance(dossier: Path) -> str:
    """Niveau choisi ; « auto » (ou rien) : minimum sur un petit processeur (4 cœurs logiques ou moins), sinon normal."""
    try:
        v = (dossier / "puissance").read_text(encoding="utf-8").strip()
    except OSError:
        v = "auto"
    return v if v in NIVEAUX else ("minimum" if (os.cpu_count() or 8) <= 4 else "normal")


class Cadence(ctypes.Structure):      # JOBOBJECT_CPU_RATE_CONTROL_INFORMATION
    _fields_ = [("drapeaux", wintypes.DWORD), ("part", wintypes.DWORD)]


def temps_processeur(pid: int) -> float:
    """Secondes de processeur utilisées par un programme depuis son départ."""
    h = k32.OpenProcess(0x1000, False, pid)
    if not h:
        return 0.0
    try:
        t = [wintypes.FILETIME() for _ in range(4)]
        if not k32.GetProcessTimes(h, *[ctypes.byref(x) for x in t]):
            return 0.0
        return sum((x.dwHighDateTime << 32) | x.dwLowDateTime for x in t[2:]) / 1e7
    finally:
        k32.CloseHandle(h)


class Frein(threading.Thread):
    """Courtes pauses du moteur pendant ses calculs (niveau minimum) : la carte graphique souffle entre deux."""

    def __init__(self):
        super().__init__(daemon=True)
        self.pid, self.rythme = 0, None
        self.nt = ctypes.WinDLL("ntdll")
        for f in (self.nt.NtSuspendProcess, self.nt.NtResumeProcess):
            f.argtypes = [wintypes.HANDLE]

    def run(self):
        vu, temps, actif, controle = 0, 0.0, False, 0.0
        while True:
            pid, rythme = self.pid, self.rythme
            if not pid or rythme is None:
                vu = 0
                time.sleep(0.5)
                continue
            t = time.time()
            if pid != vu or t - controle > 1.0:              # au repos : pas de pause pour rien
                n = temps_processeur(pid)
                actif = pid == vu and (n - temps) > 0.05 * (t - controle)
                vu, temps, controle = pid, n, t
            if not actif:
                time.sleep(0.2)
                continue
            time.sleep(rythme[0])
            h = k32.OpenProcess(0x0800, False, pid)           # PROCESS_SUSPEND_RESUME
            if not h:
                time.sleep(0.5)
                continue
            try:
                if self.nt.NtSuspendProcess(h) == 0:
                    try:
                        time.sleep(rythme[1])
                    finally:
                        self.nt.NtResumeProcess(h)
            finally:
                k32.CloseHandle(h)


class Gardien:
    def __init__(self, dossier: Path):
        self.dossier = dossier
        self.clients = dossier / "clients"
        self.clients.mkdir(parents=True, exist_ok=True)
        self.processus: subprocess.Popen | None = None
        self.travail = k32.CreateJobObjectW(None, None)
        lim = Limites()
        lim.LimitFlags = 0x2000          # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        k32.SetInformationJobObject(self.travail, 9, ctypes.byref(lim), ctypes.sizeof(lim))
        self.suspendu = False            # « arreter » demandé : pas de redémarrage avant « redemarrer »
        self.departs: list[float] = []   # heures des derniers démarrages (moteur qui s'arrête sans cesse)
        self.pret = False
        self.etat_ecrit = ""
        self.applique: tuple = ()        # (niveau, programmes) déjà réglés
        self.frein = Frein()
        self.frein.start()

    def journal(self, texte: str) -> None:
        try:
            with open(self.dossier / "gardien.log", "a", encoding="utf-8") as f:
                f.write(time.strftime("%d/%m/%Y %H:%M:%S ") + texte + "\n")
        except OSError:
            pass

    def etat(self, texte: str) -> None:
        if texte != self.etat_ecrit:
            self.etat_ecrit = texte
            (self.dossier / "etat").write_text(texte, encoding="utf-8")
            self.journal("état : " + texte)

    def nombre_clients(self) -> int:
        n = 0
        for f in self.clients.glob("*"):
            try:
                pid, cree = (int(x) for x in f.read_text(encoding="utf-8").split()[:2])
            except (OSError, ValueError):
                continue
            if heure_creation(pid) == cree:
                n += 1
            else:                         # programme disparu (plantage, fin forcée) : désinscrit
                f.unlink(missing_ok=True)
                self.journal(f"logiciel disparu : {pid}")
        return n

    def appliquer_puissance(self) -> None:
        """Processeur, priorité et pauses du niveau choisi, dès qu'il change ou que le moteur redémarre."""
        pids = [self.processus.pid] if self.en_marche() else []
        ecoute = programme_du_port(PORT) if pids and self.pret else 0
        if ecoute and ecoute not in pids:
            pids.append(ecoute)
        niveau = niveau_puissance(self.dossier)
        if (niveau, pids) == self.applique:
            return
        self.applique = (niveau, pids)
        part, priorite, rythme = NIVEAUX[niveau]
        for pid in pids:
            h = k32.OpenProcess(0x0200, False, pid)           # PROCESS_SET_INFORMATION
            if h:
                k32.SetPriorityClass(h, priorite)
                k32.CloseHandle(h)
        cadence = Cadence(0x5 if part else 0, part * 100)     # ENABLE | HARD_CAP ; 0 : plus de limite
        k32.SetInformationJobObject(self.travail, 15, ctypes.byref(cadence), ctypes.sizeof(cadence))
        self.frein.pid, self.frein.rythme = ecoute, rythme
        if pids:
            self.journal(f"puissance : {niveau} {pids}")

    def lire_demande(self) -> str:
        f = self.dossier / "demande"
        try:
            d = f.read_text(encoding="utf-8").strip()
            f.unlink()
            return d
        except OSError:
            return ""

    def en_marche(self) -> bool:
        return self.processus is not None and self.processus.poll() is None

    def arreter_moteur(self) -> None:
        self.frein.pid = 0
        if self.en_marche():
            ecoute = programme_du_port(PORT)
            self.processus.terminate()
            try:
                self.processus.wait(10)
            except subprocess.TimeoutExpired:
                self.processus.kill()
            if ecoute and heure_creation(ecoute) is not None:
                arreter_programme(ecoute)  # le vrai Python lancé par celui de .venv
        self.processus = None
        self.pret = False

    def demarrer_moteur(self) -> None:
        try:
            c = json.loads((self.dossier / "commande.json").read_text(encoding="utf-8"))
            journal = open(c.get("journal") or self.dossier / "moteur.log", "w", encoding="utf-8", errors="replace")
            arguments = list(c["arguments"])
            if niveau_puissance(self.dossier) == "minimum" and "--reserve-vram" not in arguments:
                connues = Path(c["dossier"]) / "comfy" / "cli_args.py"
                if connues.is_file() and '"--reserve-vram"' in connues.read_text(encoding="utf-8", errors="replace"):
                    arguments += ["--reserve-vram", RESERVE_MINIMUM]
            self.processus = subprocess.Popen([c["python"], *arguments], cwd=c["dossier"], stdout=journal,
                                              stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                              creationflags=subprocess.CREATE_NO_WINDOW)
        except Exception as e:            # commande absente ou illisible
            self.etat(f"erreur {e}")
            self.suspendu = True
            return
        h = k32.OpenProcess(0x0100 | 0x0001, False, self.processus.pid)
        if h:
            k32.AssignProcessToJobObject(self.travail, h)
            k32.CloseHandle(h)
        self.departs = [t for t in self.departs if time.time() - t < 120] + [time.time()]
        self.pret = False
        self.etat("demarrage")

    def tourner(self) -> None:
        global PORT
        try:
            PORT = int(json.loads((self.dossier / "commande.json").read_text(encoding="utf-8")).get("port", PORT))
        except Exception:
            pass
        self.journal(f"gardien démarré (version {VERSION}, programme {os.getpid()}, port {PORT})")
        sans_client = None
        while True:
            n = self.nombre_clients()
            demande = self.lire_demande()
            if demande == "arreter":
                self.arreter_moteur()
                self.suspendu = True
                self.etat("arrete")
            elif demande == "redemarrer":
                self.arreter_moteur()
                self.suspendu = False
                self.departs = []
            if n == 0:
                sans_client = sans_client or time.time()
                if time.time() - sans_client > ATTENTE_SANS_CLIENT:
                    self.arreter_moteur()
                    self.etat("arrete")
                    self.journal("plus aucun logiciel : moteur arrêté, gardien fermé")
                    return
            else:
                sans_client = None
                if not self.en_marche() and not self.suspendu:
                    autre = programme_du_port(PORT)
                    if autre:
                        try:
                            dossier_comfy = json.loads((self.dossier / "commande.json").read_text(encoding="utf-8"))["dossier"]
                        except Exception:
                            dossier_comfy = ""
                        restes = orphelin(autre, dossier_comfy) if dossier_comfy else []
                        if restes:                # resté d'un logiciel planté (avant le gardien) : remplacé par le nôtre
                            self.journal(f"moteur orphelin arrêté : {restes}")
                            for pid in restes:
                                arreter_programme(pid)
                            time.sleep(2)
                            autre = programme_du_port(PORT)
                    if autre and repond(PORT):
                        self.etat("externe")    # moteur d'une ancienne version d'un logiciel : utilisé tel quel
                    elif len(self.departs) >= 3:
                        self.etat("erreur le moteur s'arrête sans cesse (voir moteur.log)")
                        self.suspendu = True
                    elif not autre:
                        self.demarrer_moteur()
                elif self.en_marche() and not self.pret and repond(PORT):
                    ecoute = programme_du_port(PORT)
                    if ecoute:                  # le vrai Python peut être né avant le rattachement
                        h = k32.OpenProcess(0x0100 | 0x0001, False, ecoute)
                        if h:
                            k32.AssignProcessToJobObject(self.travail, h)
                            k32.CloseHandle(h)
                    self.pret = True
                    self.departs = []
                    self.etat("pret")
            self.appliquer_puissance()
            time.sleep(1)


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    nom = "Local\\PixaneGardienMoteur" + (sys.argv[2] if len(sys.argv) > 2 else "")
    verrou = k32.CreateMutexW(None, True, nom)
    if ctypes.get_last_error() == 183:      # ERROR_ALREADY_EXISTS : un gardien tourne déjà
        return 0
    try:
        Gardien(Path(sys.argv[1])).tourner()
    finally:
        k32.CloseHandle(verrou)
    return 0


if __name__ == "__main__":
    sys.exit(main())
