# Resolve settings once. A guided run passes its choices to the child
# makes in the environment, including a fresh input and output folder.
ifneq ($(GUIDED),1)
ifneq ($(wildcard local/otwin.local.mk),)
include local/otwin.local.mk
else
-include a/otwin.local.mk
endif
endif
