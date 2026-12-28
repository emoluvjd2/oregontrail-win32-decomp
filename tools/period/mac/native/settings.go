// Describe the Mac that saves the application. Each setting is a property
// of a machine, its open files or its disk cache. A settings file never
// lists addresses or bytes from a finished game.
package main

import (
	"fmt"
	"os"
	"strconv"
	"strings"
)

// Every name the runners understand, so a misspelling stops the build.
var settingNames = []string{
	"system zone", "system heap", "startup handles", "startup packages",
	"hold from resource", "hold until resource",
	"reused file", "reused offset",
	"open files", "application end", "application memory",
}

var settings map[string]string

func setting(name string) (string, bool) {
	if settings == nil {
		readSettings()
	}
	value, ok := settings[name]
	return value, ok
}

func numberSetting(name string, standard uint32) uint32 {
	value, ok := setting(name)
	if !ok {
		return standard
	}
	n, err := strconv.ParseUint(value, 0, 32)
	if err != nil {
		panic(fmt.Sprintf("setting %q needs a number, not %q", name, value))
	}
	return uint32(n)
}

func readSettings() {
	settings = make(map[string]string)
	path := os.Getenv("MAC_STATE")
	if path == "" {
		return
	}
	data, err := os.ReadFile(path)
	if err != nil {
		panic(err)
	}
	for i, line := range strings.Split(string(data), "\n") {
		line, _, _ = strings.Cut(line, "#")
		if strings.TrimSpace(line) == "" {
			continue
		}
		name, value, ok := strings.Cut(line, "=")
		name, value = strings.TrimSpace(name), strings.TrimSpace(value)
		known := false
		for _, each := range settingNames {
			known = known || each == name
		}
		if !ok || !known || value == "" {
			panic(fmt.Sprintf("%s line %d: unknown setting", path, i+1))
		}
		settings[name] = value
	}
}

// Start the Mac's clock at the date of the finished application.
func setClock() {
	if clock := os.Getenv("MPS_TIME"); clock != "" {
		seconds, err := strconv.ParseUint(clock, 10, 32)
		if err != nil {
			panic("invalid Macintosh clock")
		}
		writel(0x20c, uint32(seconds))
	}
}

// Set the clock and the resource routines, then run what the build asked for.
func startProgram(jumpTable uint32) {
	installResources()
	switch {
	case applicationName() != toolServer:
		startApplication(jumpTable)
	case len(os.Args) > 4 && strings.HasSuffix(os.Args[1], ":RemoveResources"):
		removeResources(os.Args[2], os.Args[3], os.Args[4:])
	default:
		initPuppetStrings(os.Args[1:])
	}
}
