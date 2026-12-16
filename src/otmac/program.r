/* Oregon Trail CD application resources, in Resource Manager list order.
   Each input is one linked binary payload, without its length prefix.
   Partial builds omit read statements for unfinished resources. */

read 'CDEF' (8, "Page", purgeable) "CDEF-8.bin";
read 'CDEF' (14, "Index", purgeable) "CDEF-14.bin";
read 'CDEF' (10, "Picture", purgeable) "CDEF-10.bin";

read 'LDEF' (1) "LDEF-1.bin";

read 'CODE' (0, preload, locked) "CODE-00.bin";
read 'CODE' (1, "Main", preload, locked) "CODE-01.bin";
read 'CODE' (2, "About", preload, locked) "CODE-02.bin";
read 'CODE' (3, "Init", preload, locked) "CODE-03.bin";
read 'CODE' (4, "Main2", preload, locked) "CODE-04.bin";
read 'CODE' (5, "Attract", preload, locked) "CODE-05.bin";
read 'CODE' (6, "Animator", preload, locked) "CODE-06.bin";
read 'CODE' (7, "Main3", preload, locked) "CODE-07.bin";
read 'CODE' (8, "Buy", preload, locked) "CODE-08.bin";
read 'CODE' (9, "Config", preload, locked) "CODE-09.bin";
read 'CODE' (10, "Display", preload, locked) "CODE-10.bin";
read 'CODE' (11, "Ending", preload, locked) "CODE-11.bin";
read 'CODE' (12, "Export", preload, locked) "CODE-12.bin";
read 'CODE' (13, "Game", preload, locked) "CODE-13.bin";
read 'CODE' (14, "Hunt", preload, locked) "CODE-14.bin";
read 'CODE' (15, "Message", preload, locked) "CODE-15.bin";
read 'CODE' (16, "Management", preload, locked) "CODE-16.bin";
read 'CODE' (17, "Model", preload, locked) "CODE-17.bin";
read 'CODE' (18, "Raft", preload, locked) "CODE-18.bin";
read 'CODE' (19, "River", preload, locked) "CODE-19.bin";
read 'CODE' (20, "Startup", preload, locked) "CODE-20.bin";
read 'CODE' (21, "UnPack", preload, locked) "CODE-21.bin";
read 'CODE' (22, "SANELIB", preload, locked) "CODE-22.bin";
read 'CODE' (23, "%A5Init", preload, locked) "CODE-23.bin";
