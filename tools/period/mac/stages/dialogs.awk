# Split the demo additions into Rez input files. Save the retail dialog
# references separately. Startup (2101) precedes the item color tables
# in the retail edition. ORGN and vers are installed with the demo.
BEGIN { part="common" }
/^include "AboutItems" 'ictb'/ { part="styles" }
/^include "AboutItems" 'DITL'/ { part="dialogs" }
/^data 'MECC' \(4,/ { part="owner" }
{ print > ("work/" part ".r") }
part == "dialogs" && /^(include|data) / {
    window = /\(2101[,)]/ ? "startup" : "others"
    if (/^data '(ORGN|vers)'/) window=""
}
part == "dialogs" && window != "" {
    sub(/"AboutItems"/, "\"RetailItems\"")
    print > ("work/" window ".r")
}
