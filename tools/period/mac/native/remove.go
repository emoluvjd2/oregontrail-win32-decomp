// Remove resources from a finished application, as a resource editor does.
// The Resource Manager opens the document, forgets each resource and writes
// the fork again on closing. No editor is needed.
package main

import (
	"fmt"
	"os"
	"strconv"
	"strings"
)

func checkResource(action string) {
	if err := int16(readw(0xa60)); err != 0 {
		panic(fmt.Sprintf("%s: Resource Manager error %d", action, err))
	}
}

// Arguments: a file in the current folder, a resource type and the IDs.
func removeResources(name, kind string, ids []string) {
	otherFiles()
	folder, err := os.Getwd()
	if err != nil {
		panic(err)
	}
	path, _ := pushzero(256)
	writePstring(path, unicodeToMacOrPanic(name))
	pushw(0)
	pushl(path)
	pushw(dirID(folder))
	pushw(3)      // read and write
	lineA(0xa9c4) // OpenRFPerm
	ref := popw()
	checkResource("open " + name)
	for _, each := range ids {
		id, err := strconv.ParseInt(each, 10, 16)
		if err != nil || len(kind) != 4 {
			panic("expected a resource type and IDs")
		}
		pushl(0)
		pushl(uint32(kind[0])<<24 | uint32(kind[1])<<16 | uint32(kind[2])<<8 | uint32(kind[3]))
		pushw(uint16(id))
		lineA(0xa9a0) // GetResource
		resource := popl()
		if resource == 0 {
			panic("no " + kind + " " + each)
		}
		pushl(resource)
		lineA(0xa9ad) // RmveResource
		checkResource("remove " + each)
	}
	pushw(ref)
	lineA(0xa99a) // CloseResFile
	checkResource("close")
	fmt.Println("Removed " + kind + " " + strings.Join(ids, " "))
	os.Exit(0)
}
