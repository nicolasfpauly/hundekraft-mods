# Library 0.7.4

[Controls and current release](https://github.com/nicolasfpauly/library.knl)

Press Tape or switch screens to leave Library. A short orange click in the list does nothing. Hold orange for two seconds to delete the selected clip and stay in the list. After lifting a loop, press Tape before choosing where to drop it.

## Finder sync

Press **Shift + COM → T3 (DISK)**. Open `library` in Finder. Rename or delete individual files in `clips`, `loops`, `recordings` or `files`. Keep the extension and limit clip and loop names to 14 characters. Use letters, digits, spaces, dots, hyphens and underscores.

Add WAV or AIFF samples to `files`, including subfolders. Library converts them to 44.1 kHz mono, up to 90 seconds. Use a new name to import a different sound. Removing a whole folder leaves its contents on the OP-1.

**Eject the volume in Finder before leaving DISK.** Library retries a failed disk read twice. Check Qennel’s device log if an edit fails.

Finder deletions are permanent once synced. If Library detects older recovery copies, the first **Shift + Tape** after startup offers to clear those archives. Press **Shift + T1** to permanently remove them or **T2** to keep them for now.
