set(APP_NAME     "SCXtool")
set(APP_ORG      "SCXtool")
set(APP_EXE_NAME "SCXtool")
set(APP_VERSION  "0.6.0")
set(APP_USER_MODEL_ID "SCXtool.App")
set(APP_UPDATE_REPO "Ishikudeska/SCXtool" CACHE STRING "GitHub owner/repo for the update check")

option(APP_PORTABLE "Portable build: keep settings and data next to the executable" OFF)

if(APP_PORTABLE)
    set(APP_PORTABLE_BOOL true)
else()
    set(APP_PORTABLE_BOOL false)
endif()
