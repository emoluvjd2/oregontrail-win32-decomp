        switch (dis->itemAction) {
        case ODA_DRAWENTIRE:
            switch (wParam) {
            case kFord:
                dlgInfo->fordUp.Display(dis->hDC);
                break;
            case kCaulk:
                dlgInfo->caulkUp.Display(dis->hDC);
                break;
            case kFerry:
                dlgInfo->ferryUp.Display(dis->hDC);
                break;
            case kGuide:
                dlgInfo->indianUp.Display(dis->hDC);
                break;
            case kWait:
                dlgInfo->waitUp.Display(dis->hDC);
                break;
            case kExplain:
                dlgInfo->explainUp.Display(dis->hDC);
                break;
            case kCancel:
                dlgInfo->cancelUp.Display(dis->hDC);
                break;
            }
            break;
        case ODA_SELECT:
            if (dis->itemState & ODS_SELECTED) {
                // Use the pressed image only while the button is held.
                switch (wParam) {
                case kFord:
                    dlgInfo->fordDown.Display(dis->hDC);
                    break;
                case kCaulk:
                    dlgInfo->caulkDown.Display(dis->hDC);
                    break;
                case kFerry:
                    dlgInfo->ferryDown.Display(dis->hDC);
                    break;
                case kGuide:
                    dlgInfo->indianDown.Display(dis->hDC);
                    break;
                case kWait:
                    dlgInfo->waitDown.Display(dis->hDC);
                    break;
                case kExplain:
                    dlgInfo->explainDown.Display(dis->hDC);
                    break;
                case kCancel:
                    dlgInfo->cancelDown.Display(dis->hDC);
                    break;
                }
            } else {
                // Restore the raised image on release.
                switch (wParam) {
                case kFord:
                    dlgInfo->fordUp.Display(dis->hDC);
                    break;
                case kCaulk:
                    dlgInfo->caulkUp.Display(dis->hDC);
                    break;
                case kFerry:
                    dlgInfo->ferryUp.Display(dis->hDC);
                    break;
                case kGuide:
                    dlgInfo->indianUp.Display(dis->hDC);
                    break;
                case kWait:
                    dlgInfo->waitUp.Display(dis->hDC);
                    break;
                case kExplain:
                    dlgInfo->explainUp.Display(dis->hDC);
                    break;
                case kCancel:
                    dlgInfo->cancelUp.Display(dis->hDC);
                    break;
                }
            }
            break;
        }
