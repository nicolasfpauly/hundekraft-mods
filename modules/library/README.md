# Library 0.7.1

[Controls and current release](https://github.com/nicolasfpauly/library.knl)

Press Tape or switch screens to leave Library. A short orange click in the list does nothing. Hold orange for two seconds to delete the selected clip and stay in the list. After lifting a loop, press Tape before choosing where to drop it.

## Finder sync

Press **Shift + COM → T3 (DISK)**. Open `library` in Finder. Rename or delete individual files in `clips`, `loops`, `recordings` or `files`. Keep the extension and limit clip and loop names to 14 characters. Use letters, digits, spaces, dots, hyphens and underscores.

Add WAV or AIFF samples to `files`, including subfolders. Library converts them to 44.1 kHz mono, up to 90 seconds. Use a new name to import a different sound. Removing a whole folder leaves its contents on the OP-1.

**Eject the volume in Finder before leaving DISK.** Library applies changes on exit or restart. A file conflict leaves the original in place. Check Qennel’s device log for details.

Deleted audio stays on the OP-1 and appears in `library/recovered` on the next DISK visit. To restore a file, copy it into the original folder, remove the numeric prefix and choose an unused name. Recovery copies use internal storage and are never purged automatically.
