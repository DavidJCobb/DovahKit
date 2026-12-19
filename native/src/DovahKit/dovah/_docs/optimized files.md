
# Optimized files

ESP files have an "optimized" flag in their header which indicates that the file has been restructured. **As of this writing, DovahKit does not support optimized files.**

From what I've heard, in an optimized file, the child GRUPs of all parent forms[^fo4-qust] are moved to the end of the file. At their original locations, the file contains GRUP structs whose signatures are `TOFT` instead of `GRUP`, and whose "form ID" fields are the file offsets of the relocated GRUPs.

[^fo4-qust]: I'm told that in Fallout 4, quests' child groups are subject to this system as well.

So basically:

```
WRLD
   TOFT
WRLD
   TOFT
...
blah blah blah
...
GRUP [for WRLD]
   GRUP [block]
      GRUP [sub-block]
         ...
GRUP [for WRLD]
   GRUP [block]
      GRUP [sub-block]
         ...
<EOF>
```

This change would have the effect of co-locating the serialized data of every form that is (or may be) loaded on demand during play. The exact benefits that this would have will probably depend on the underlying storage media that the game is being run from.
