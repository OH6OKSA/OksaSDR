# aether-mobile — touch client that links libaethercore in-process and talks to
# the radio directly (no PC or aetherd in between). Configured from the root
# CMakeLists.txt only when AETHER_MOBILE is ON. See mobile/README.md.

# QuickDialogs2: the Log tab's file picker (ADIF import).
find_package(Qt6 6.12 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 GuiPrivate)

qt_standard_project_setup(REQUIRES 6.12)

# The name the radio is told and shows its other stations (roadmap 192).
set_property(SOURCE ${CMAKE_SOURCE_DIR}/src/models/RadioModel.cpp TARGET_DIRECTORY aethercore
    APPEND PROPERTY COMPILE_DEFINITIONS "AETHER_CLIENT_PROGRAM=\"OksaSDR\"")

# Core reads ":/..." assets (demo voice, band plans) from the executable's
# resources, like the desktop app. radar.qrc is map-only and stays out.
qt_add_resources(AETHER_MOBILE_RESOURCES ${CMAKE_SOURCE_DIR}/resources/resources.qrc)

qt_add_executable(aether-mobile
    src/main.cpp
    src/MobileEngine.cpp
    src/MobileEngine.h
    src/RadioListModel.cpp
    src/RadioListModel.h
    src/SpectrumItem.cpp
    src/SpectrumItem.h
    src/SpectrumPalette.h
    src/NoiseFloorTracker.h
    src/Spectrum3DItem.cpp
    ${CMAKE_SOURCE_DIR}/src/gui/MemoryCommands.cpp
    ${CMAKE_SOURCE_DIR}/src/gui/ModeFilterPresets.cpp
    src/Spectrum3DItem.h
    src/ScreenAwake.h
    src/LogBuffer.cpp
    src/DevLink.cpp
    src/ShotPlan.cpp
    src/PencilMenus.cpp
    src/PointerWatch.cpp
    src/StallWatch.cpp
    src/ShotPlan.h
    src/PencilMenus.h
    src/PointerWatch.h
    src/StallWatch.h
    src/EchoAudit.cpp
    src/TrackpadScrollPhases.cpp
    src/QsoLog.cpp
    src/QsoLog.h
    src/Ft8Engine.cpp
    src/Ft8Engine.h
    src/NtpClock.cpp
    src/NtpClock.h
    src/MobileEngineDigi.cpp
    src/MobileEngineTextModes.cpp
    src/MobileEngineEssbRec.cpp
    src/MobileEngineMaestro.cpp
    src/MobileEngineKx3.cpp
    src/MobileEngineLink.cpp
    src/MobileEngineStation.cpp
    src/LinkOpener.cpp
    src/DeskNotes.cpp
    src/DeskNotes.h
    src/DeskWatch.cpp
    src/StoreCopy.cpp
    src/StoreCopy.h
    src/MobileEngineDisplayPicture.cpp
    src/MobileEngineSstv.cpp
    src/MobileEngineRade.cpp
    src/MobileEngineOnlineLog.cpp
    src/MobileEngineQrzLog.cpp
    src/MobileEnginePota.cpp
    src/MobileEngineLotw.cpp
    src/FramePacer.cpp
    src/MobileEngineAtuPreTune.cpp
    src/MobileEngineUpdate.cpp
    src/MobileEngineCalls.cpp
    src/MobileEngineCwTune.cpp
    src/MobileWorkspace.cpp
    src/MobileWorkspace.h
    # The desktop's Workspace Canvas model (RFC #4887), widget-free: the own
    # layouts' rules and stored form (roadmap 113).
    ${CMAKE_SOURCE_DIR}/src/gui/workspace/WorkspaceGeometry.cpp
    ${CMAKE_SOURCE_DIR}/src/gui/workspace/CanvasInteraction.cpp
    ${CMAKE_SOURCE_DIR}/src/gui/workspace/WorkspaceDocument.cpp
    src/MobileEngineVoiceLog.cpp
    src/MobileEngineSmartLink.cpp
    src/MobileEngineStart.cpp
    src/MobileEngineSharedAdif.cpp
    src/MobileEngineLogger32.cpp
    src/MobileEngineLoggerUdp.cpp
    src/MobileEngineSetups.cpp
    src/MobileEngineAgcAuto.cpp
    src/MobileEngineAdaptive.cpp
    src/MobileEngineMidi.cpp
    src/MobileEngineUlanzi.cpp
    src/MobileEngineFlexControl.cpp
    src/MobileEnginePttKey.cpp
    src/MobileEnginePttButton.cpp src/BlePttButton.cpp src/BlePttButton.h
    src/MobileEngineWatch.cpp src/WatchTalk.cpp src/WatchTalk.h src/WatchLink.h
    src/TxDeadman.cpp src/TxDeadman.h src/WatchPtt.cpp src/WatchPtt.h src/WatchVoice.cpp src/WatchVoice.h src/WatchSound.cpp src/WatchSound.h
    src/MobileEngineKeyMap.cpp
    src/MobileEngineScreenReader.cpp
    src/MobileEnginePicker.cpp
    src/MobileEngineSpotAlerts.cpp
    src/RenewedNet.h
    src/FlexReceiver.h src/FlexReceiver.cpp src/ReceiveOnlyCommands.h src/MobileEngineFlexRx.cpp
    src/MobileEngineTwo.cpp src/TwoRadios.h src/TwoRadios.cpp
    src/SpotRules.h
    src/SpotRules.cpp
    src/WatchedSpot.h
    src/WatchedSpot.cpp
    src/SpotWatch.h
    src/SpotWatch.cpp
    src/MobileEngineSpotDxcc.cpp
    src/LotwUsers.h
    src/LotwUsers.cpp
    src/MobileEngineLotwUsers.cpp
    src/MobileEngineSpotFeeds.cpp
    src/MobileEngineBandConditions.cpp
    src/MobileEngineSpaceWeather.cpp
    src/MobileEngineJs8.cpp
    src/MobileEngineSwrSweep.cpp
    src/MobileEngineRxRec.cpp
    src/MobileEngineLux.cpp
    src/MobileEngineRotator.cpp src/Rotator.h src/Rotator.cpp
    src/SerialLink.cpp
    src/MiniMqtt.cpp
    src/MiniMqtt.h
    src/AdifDxcc.h
    src/AlertPush.h
    src/AlertPush.cpp
    src/PushNotes.h
    src/PushNotes.cpp
    src/MobileEngineAlertPush.cpp
    src/MobileEngineDigitalMax.cpp
    src/MobileEngineAmp.cpp
    src/MobileEngineDriveLimit.cpp
    src/MobileEngineKpa.cpp
    src/MobileEngineElecraft.cpp
    src/Kpa1500Reader.cpp
    src/Kpa1500Reader.h
    src/MobileEngine4o3a.cpp
    src/MobileEngineDoctor.cpp
    src/MobileEngineFreeDv.cpp
    src/PskReporterUpload.cpp
    src/TrackpadScrollPhases.h
    src/EchoAudit.h
    src/DevLink.h
    src/LogBuffer.h
    src/SecureStore.h
    src/AudioSession.h
    src/ShareText.h
    src/PhotoPicker.h
    src/Haptics.h
    src/TextScale.h
    src/DeviceId.h
    src/SideKeys.h
    src/KeyboardGuard.h
    src/RightClick.h
    src/MidiPairing.h
    src/VoiceInput.h
    src/CallsignSpeech.h
    src/CallsignSpeech.cpp
    ${AETHER_MOBILE_RESOURCES}
)
# Roadmap 483: the program file is OksaSDR on every platform (OksaSDR.app
# and its executable on iOS / Mac, libOksaSDR on Android, OksaSDR in the
# AppImage, OksaSDR.exe on Windows); the CMake target stays aether-mobile
# and the bundle id, so updates and settings carry over.
set_target_properties(aether-mobile PROPERTIES OUTPUT_NAME OksaSDR)
# A desktop Linux build keeps aether-mobile beside it as a link, so scripts
# that start build-mobile/mobile/aether-mobile run this build and never a
# stale binary of the old name (the AppImage copies only OksaSDR).
if(UNIX AND NOT APPLE AND NOT ANDROID)
    add_custom_command(TARGET aether-mobile POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E create_symlink OksaSDR aether-mobile
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        VERBATIM)
endif()
if(IOS)
    target_sources(aether-mobile PRIVATE ios/ScreenAwake.mm ios/SecureStore.mm ios/AudioSession.mm ios/ShareText.mm
                                         ios/WatchLink.mm ios/SideKeys.mm ios/Haptics.mm ios/TextScale.mm ios/KeyboardGuard.mm ios/RightClick.mm
                                         ios/DeviceId.mm ios/MidiPairing.mm ios/VoiceInput.mm ios/PushNotes.mm ios/PhotoPicker.mm
                                         src/VoskSpeech.h src/VoskSpeech.cpp
                                         src/SignedEntitlements.h src/SignedEntitlements.cpp)
    target_link_libraries(aether-mobile PRIVATE "-framework Security" "-framework AVFAudio" "-framework GameController" "-framework MediaPlayer"
                                                "-framework MessageUI" "-framework CoreAudioKit" "-framework Speech"
                                                "-framework UserNotifications" "-framework PhotosUI" "-framework WatchConnectivity")
    # Vosk for logging by voice (roadmap 81): Alphacephei's iOS libvosk
    # (static, arm64; BLAS and LAPACK from Accelerate) and the English model
    # in the bundle (vosk/en-us), as the iOS workflow unpacks them. Without
    # it the voice button uses Apple's recogniser.
    set(AETHER_IOS_VOSK_DIR "" CACHE PATH "libvosk.a (arm64), en-us/ (the model) and LICENSE for iOS")
    if(AETHER_IOS_VOSK_DIR)
        target_compile_definitions(aether-mobile PRIVATE AETHER_IOS_VOSK=1)
        target_link_libraries(aether-mobile PRIVATE "${AETHER_IOS_VOSK_DIR}/libvosk.a" "-framework Accelerate")
        file(GLOB_RECURSE _vosk_files RELATIVE "${AETHER_IOS_VOSK_DIR}/en-us" "${AETHER_IOS_VOSK_DIR}/en-us/*")
        foreach(_f IN LISTS _vosk_files)
            get_filename_component(_d "${_f}" DIRECTORY)
            set(_at "Resources/vosk/en-us")
            if(_d)
                set(_at "${_at}/${_d}")
            endif()
            target_sources(aether-mobile PRIVATE "${AETHER_IOS_VOSK_DIR}/en-us/${_f}")
            set_source_files_properties("${AETHER_IOS_VOSK_DIR}/en-us/${_f}" PROPERTIES MACOSX_PACKAGE_LOCATION "${_at}")
        endforeach()
        target_sources(aether-mobile PRIVATE "${AETHER_IOS_VOSK_DIR}/LICENSE")
        set_source_files_properties("${AETHER_IOS_VOSK_DIR}/LICENSE" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/vosk")
        list(LENGTH _vosk_files _n)
        message(STATUS "Vosk for iOS: ${_n} model files from ${AETHER_IOS_VOSK_DIR}")
    else()
        message(WARNING "AETHER_IOS_VOSK_DIR not set: the voice button uses Apple's recogniser")
    endif()
elseif(ANDROID)
    target_sources(aether-mobile PRIVATE android/AndroidJni.h android/ScreenAwake.cpp android/SecureStore.cpp
                                         src/WatchLink.cpp src/AudioSession.cpp android/ShareText.cpp src/SideKeys.cpp android/KeyLog.cpp src/PhotoPicker.cpp
                                         android/Haptics.cpp android/TextScale.cpp src/DeviceId.cpp src/KeyboardGuard.cpp src/RightClick.cpp
                                         android/MidiPairing.cpp android/VoiceInput.cpp
                                         src/VoskSpeech.h src/VoskSpeech.cpp)
    target_include_directories(aether-mobile PRIVATE src)
else()
    target_sources(aether-mobile PRIVATE src/ScreenAwake.cpp src/SecureStore.cpp src/AudioSession.cpp src/ShareText.cpp src/PhotoPicker.cpp
                                         src/WatchLink.cpp src/SideKeys.cpp src/Haptics.cpp src/TextScale.cpp src/KeyboardGuard.cpp src/RightClick.cpp
                                         src/DeviceId.cpp src/MidiPairing.cpp src/VoiceInput.cpp
                                         src/VoskSpeech.h src/VoskSpeech.cpp)
    target_link_libraries(aether-mobile PRIVATE ${CMAKE_DL_LIBS})
    # The desktop's Secret Service (GNOME Keyring, KWallet, KeePassXC) for
    # the secrets, through qtkeychain (roadmap 91; the AppImage builds it
    # with scripts/setup/setup-qtkeychain.sh). Without it they stay in a file
    # only this user can read, as in the development build.
    if(Qt6Keychain_FOUND)
        target_compile_definitions(aether-mobile PRIVATE OKSASDR_KEYCHAIN=1)
        target_link_libraries(aether-mobile PRIVATE Qt6Keychain::Qt6Keychain)
        if(WIN32)
            message(STATUS "OksaSDR: secrets in the Windows Credential Manager (qtkeychain)")
        else()
            message(STATUS "OksaSDR: secrets in the Secret Service (qtkeychain)")
        endif()
    else()
        message(STATUS "OksaSDR: no qtkeychain, secrets in a file only this user can read")
    endif()
    if(NOT APPLE)
        # The window's icon (the AppImage's entry and icon: mobile/linux).
        qt_add_resources(aether-mobile "linux_icon" PREFIX "/" BASE linux FILES linux/oksasdr.png)
        # The app's own function names in a stalled thread's stack
        # (StallWatch), kept in the dynamic symbols the AppImage's strip
        # leaves (roadmap 91 f).
        if(UNIX)
            target_link_options(aether-mobile PRIVATE -rdynamic)
        endif()
    endif()
endif()

# The live translation's pages (roadmap 585), in a build with it only. The
# released builds have it (.github/workflows/mobile-*.yml); off here, as it
# needs Rust to build its library.
option(OKSASDR_LIVE_TRANSLATION "Live translation of received speech (needs mobile/tools/build-speech.sh)" OFF)
# A trial of the live translation on a phone of one's own: measures of it in
# the app's log, its languages from a server at home, and on Android an app
# of its own beside the released one (mobile/tools/android-trial-dir.py).
option(OKSASDR_TRIAL "A trial build of the live translation, never released" OFF)
if(OKSASDR_TRIAL)
    set(OKSASDR_LIVE_TRANSLATION ON)
    target_compile_definitions(aether-mobile PRIVATE OKSASDR_TRIAL=1)
endif()
set(OKSASDR_TRANSLATION_QML)
if(OKSASDR_LIVE_TRANSLATION)
    set(OKSASDR_TRANSLATION_QML qml/CaptionBox.qml qml/CaptionText.qml qml/TranslationColours.js
        qml/TranslationLanguages.qml qml/TranslationQuick.qml qml/TranslationSetup.qml)
    if(OKSASDR_TRIAL)
        list(APPEND OKSASDR_TRANSLATION_QML qml/TranslationTrial.qml)
    endif()
endif()

# Must precede qt_add_qml_module, which reads it when writing the qmldir.
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(aether-mobile
    URI AetherMobile
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ConnectPage.qml
        qml/OperatePage.qml
        qml/Theme.qml
        qml/FrequencyDialog.qml
        qml/LogPage.qml
        qml/PanadapterView.qml
        qml/SpotTag.qml
        qml/SpotBox.qml
        qml/RotatorCompass.qml
        qml/RotatorLabel.qml
        qml/RotatorBlock.qml
        qml/RotatorBody.qml
        qml/RotatorPanel.qml
        qml/RotatorOffer.qml
        qml/RotatorSetup.qml
        qml/PanMiniView.qml
        qml/PanLayout.js
        qml/RadioSlices.js
        qml/AppButton.qml
        qml/BandMarks.qml
        qml/RouteIcon.qml
        qml/MenuIcon.qml
        qml/TopButton.qml
        qml/CwKeyboardPaddles.qml
        qml/ControlsPanel.qml
        qml/FloatingControls.qml
        qml/ControlsWindow.qml
        qml/MeterView.qml
        qml/AllScalesGauge.qml
        qml/AnalogGauge.qml
        qml/BarGauge.qml
        qml/AlertMuteChoices.qml
        qml/BackspaceIcon.qml
        qml/BellOffIcon.qml
        qml/PasswordField.qml
        qml/OperateKeys.qml
        qml/MeterMarks.js
        qml/AntennaNames.js
        qml/SupportLink.js
        qml/CallsModes.js
        qml/TxControls.qml
        qml/EssbControls.qml
        qml/TxChainView.qml
        qml/RxControls.qml
        qml/SliceBar.qml
        qml/SliceMenu.qml
        qml/SlicePowerPopup.qml
        qml/CwControls.qml
        qml/DisplayControls.qml
        qml/SpotsControls.qml
        qml/CwMemoryEditor.qml
        qml/SerialNumberRows.qml
        qml/ProsignKeys.qml
        qml/TextMacroEditor.qml
        qml/DvkSlotMenu.qml
        qml/EssbSlotMenu.qml
        qml/ModeButton.qml
        qml/FilterChooser.qml
        qml/ChooserPopup.qml
        qml/AgcChooser.qml
        qml/RepeatButton.qml
        qml/AppSlider.qml
        qml/AppTextField.qml
        qml/RealDualFace.qml
        qml/RealFrame.qml
        qml/RealFrequency.qml
        qml/RealKx3Key.qml
        qml/RealKeyFace.qml
        qml/RealKnob.qml
        qml/RealButtonLight.qml
        qml/RealLight.qml
        qml/RealLightPicture.qml
        qml/RealMaestroKey.qml
        qml/RealMeterWindow.qml
        qml/RealPaint.qml
        qml/RealPaintPicture.qml
        qml/RealSlider.qml
        qml/RealVfoFace.qml
        qml/RealWell.qml
        qml/SegmentText.qml
        qml/FineSlider.qml
        qml/HintsDialog.qml
        qml/PopupScroll.qml
        qml/PanelHeader.qml
        qml/PanelContent.qml
        qml/PageScroll.qml
        qml/PttButton.qml
        qml/NetworkBadge.qml
        qml/NetworkDialog.qml
        qml/RadioSetupPage.qml
        qml/BigButtonsView.qml
        qml/SetupSuggestion.qml
        qml/UpdateOffer.qml
        qml/BatteryNotice.qml
        qml/QsyNotice.qml
        qml/SimpleStart.qml
        qml/PullToCheck.qml
        qml/MacroButton.qml
        qml/CwxColoursSetup.qml
        qml/StartMenu.qml
        qml/EditRadios.qml
        qml/RadioEditor.qml
        qml/StationButtonDialog.qml
        qml/StationButtons.qml
        qml/StationButtonsEditor.qml
        qml/CallChip.qml
        qml/ColourLegend.qml
        qml/ColourPalette.qml
        qml/CwTuneMark.qml
        qml/LongField.qml
        qml/LayoutCanvas.qml
        qml/LinkWaiting.qml
        qml/CanvasBlock.qml
        qml/FrequencyBlock.qml
        qml/StepSizeBlock.qml
        qml/ModeBlock.qml
        qml/InfoBlock.qml
        qml/TuneGroup.qml
        qml/AtuPreTunePanel.qml
        qml/AmpStateChip.qml
        qml/TunerStateChip.qml
        qml/KnobWheel.qml
        qml/VfoKnob.qml
        qml/AppDialog.qml
        qml/AppMenu.qml
        qml/RealOver.qml
        qml/DualKnob.qml
        qml/MaestroSliceKnobs.qml
        qml/MaestroTxKeys.qml
        qml/MaestroAbKeys.qml
        qml/MaestroKey.qml
        qml/MaestroStepLock.qml
        qml/Kx3Keys.qml
        qml/Kx3Knobs.qml
        qml/Kx3Lcd.qml
        qml/Kx3Adjust.qml
        qml/Kx3Plate.qml
        qml/Kx3Lamp.qml
        qml/Kx3Case.qml
        qml/Kx3BKnob.qml
        qml/Kx3VfoMarks.qml
        qml/PasteHit.qml
        qml/ButtonGridBlock.qml
        qml/SliceChip.qml
        qml/SlicesBlock.qml
        qml/MeterBlock.qml
        qml/AddressDialog.qml
        qml/Caret.qml
        qml/MeterBadge.qml
        qml/InfoPanel.qml
        qml/EqControls.qml
        qml/ProfileControls.qml
        qml/MemoryControls.qml
        qml/LogControls.qml
        qml/LoggingSetup.qml
        qml/NewLogDialog.qml
        qml/ContactsDialog.qml
        qml/QsoEditDialog.qml
        qml/DeleteAllDialog.qml
        qml/AppSetup.qml
        qml/SpotsSetup.qml
        qml/AlertSetup.qml
        qml/AlertPage.qml
        qml/FtxSetup.qml
        qml/CwKeyingSetup.qml
        qml/PttKeySetup.qml
        qml/SpotAlertBanner.qml
        qml/VoiceButton.qml
        qml/OffsetEditor.qml
        qml/HzEditor.qml
        qml/RadioMark.qml
        qml/ChainTag.qml
        qml/DigiControls.qml
        qml/FreeDvControls.qml
        qml/FreeDvWhere.qml
        qml/GuideBox.qml
        qml/WhatIsThis.qml
        qml/WhatTexts.qml
        qml/RttyControls.qml
        qml/SstvControls.qml
        qml/AmpControls.qml
        qml/Kat500Controls.qml
        qml/GeniusControls.qml
        qml/MacrosPanel.qml
        qml/AppScrollBar.qml
        qml/AppComboBox.qml
        qml/PhoneOperatePage.qml
        qml/SecondRadio.qml
        qml/RadioDisplay.qml
        qml/RadioNameTag.qml
        qml/CertificateDialog.qml
        qml/StationConflictDialog.qml
        qml/StationsDialog.qml
        qml/StepButton.qml
        qml/SectionTab.qml
        qml/Js8Panel.qml
        ${OKSASDR_TRANSLATION_QML}
)

# The generated QML type registrations include the headers by bare name.
target_include_directories(aether-mobile PRIVATE src)

# FT8 / FT4 (ft8_lib, MIT; third_party/ft8_lib). Its KISS FFT exports the
# same names as RADE's copy in libaethercore, so they are renamed here.
set(FT8LIB_DIR ${CMAKE_SOURCE_DIR}/third_party/ft8_lib)
add_library(ft8lib STATIC
    ${FT8LIB_DIR}/ft8/constants.c
    ${FT8LIB_DIR}/ft8/crc.c
    ${FT8LIB_DIR}/ft8/decode.c
    ${FT8LIB_DIR}/ft8/encode.c
    ${FT8LIB_DIR}/ft8/ldpc.c
    ${FT8LIB_DIR}/ft8/message.c
    ${FT8LIB_DIR}/ft8/text.c
    ${FT8LIB_DIR}/common/monitor.c
    ${FT8LIB_DIR}/fft/kiss_fft.c
    ${FT8LIB_DIR}/fft/kiss_fftr.c
)
target_include_directories(ft8lib PUBLIC ${FT8LIB_DIR})
target_compile_definitions(ft8lib PRIVATE
    kiss_fft=ftx_kiss_fft
    kiss_fft_alloc=ftx_kiss_fft_alloc
    kiss_fft_cleanup=ftx_kiss_fft_cleanup
    kiss_fft_next_fast_size=ftx_kiss_fft_next_fast_size
    kiss_fft_stride=ftx_kiss_fft_stride
    kiss_fftr=ftx_kiss_fftr
    kiss_fftr_alloc=ftx_kiss_fftr_alloc
    kiss_fftri=ftx_kiss_fftri
)
if(MSVC)
    target_compile_options(ft8lib PRIVATE /w)
else()
    target_compile_options(ft8lib PRIVATE -w)
endif()
target_link_libraries(aether-mobile PRIVATE ft8lib)

# JS8 (roadmap 468): JS8Call-improved's modem and message layer, GPLv3, in
# third_party/js8call (its README.oksasdr.md: no Boost, no Eigen, pocketfft
# for the float FFTs, the JSC dictionary read from a compressed resource).
set(JS8_DIR ${CMAKE_SOURCE_DIR}/third_party/js8call)
target_sources(aether-mobile PRIVATE
    ${JS8_DIR}/JS8.cpp ${JS8_DIR}/JS8.h ${JS8_DIR}/FrequencyTracker.cpp
    ${JS8_DIR}/Varicode.cpp ${JS8_DIR}/Varicode.h ${JS8_DIR}/DecodedText.cpp
    ${JS8_DIR}/JSC.cpp ${JS8_DIR}/js8globals.cpp
    src/Js8Engine.cpp src/Js8Engine.h)
target_include_directories(aether-mobile PRIVATE ${JS8_DIR})
qt_add_resources(aether-mobile "js8_jsc" PREFIX "/js8" BASE ${JS8_DIR} FILES ${JS8_DIR}/jsc.qz)

# Roadmap 563: the alerts of a closed app on Windows and Linux are judged by
# the sender's own code (DeskWatch); Linux shows them over D-Bus (DeskNotes).
if(NOT IOS AND NOT ANDROID AND NOT APPLE)
    target_sources(aether-mobile PRIVATE alertd/src/AlertDesk.cpp alertd/src/DeviceBook.cpp)
    if(NOT WIN32)
        find_package(Qt6 REQUIRED COMPONENTS DBus)
        target_link_libraries(aether-mobile PRIVATE Qt6::DBus)
    endif()
endif()

# Roadmap 567: a Bluetooth push-to-talk button over Qt Bluetooth. A build
# without the module has no such row in Setup; the released ones ask for it.
option(OKSASDR_BLUETOOTH "Fail the configuration when Qt Bluetooth is missing" OFF)
if(OKSASDR_BLUETOOTH)
    find_package(Qt6 REQUIRED COMPONENTS Bluetooth)
else()
    find_package(Qt6 QUIET OPTIONAL_COMPONENTS Bluetooth)
endif()
if(TARGET Qt6::Bluetooth)
    target_link_libraries(aether-mobile PRIVATE Qt6::Bluetooth)
    target_compile_definitions(aether-mobile PRIVATE HAVE_BLE_PTT)
    message(STATUS "OksaSDR: Bluetooth PTT button: yes")
else()
    message(STATUS "OksaSDR: Bluetooth PTT button: no (Qt Bluetooth not found)")
endif()

# Roadmap 585: received speech in another language as English text. Off: not a
# byte of it is in the build. On: the Rust library of third_party/speech is
# linked in (mobile/tools/build-speech.sh TARGET builds it first).
if(OKSASDR_LIVE_TRANSLATION)
    if(IOS)
        set(_speech ios)
        if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
            set(_speech ios-sim)
        endif()
    elseif(ANDROID)
        set(_speech android)
    elseif(APPLE)
        set(_speech mac)
    elseif(WIN32)
        set(_speech windows)
    else()
        set(_speech linux)
    endif()
    set(OKSASDR_SPEECH_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/speech")
    set(OKSASDR_SPEECH_LIB "${OKSASDR_SPEECH_DIR}/lib/${_speech}/liboksaspeech.a")
    if(WIN32)
        set(OKSASDR_SPEECH_LIB "${OKSASDR_SPEECH_DIR}/lib/${_speech}/oksaspeech.lib")
    endif()
    if(NOT EXISTS "${OKSASDR_SPEECH_LIB}")
        message(FATAL_ERROR "OKSASDR_LIVE_TRANSLATION: ${OKSASDR_SPEECH_LIB} is missing; run mobile/tools/build-speech.sh ${_speech}")
    endif()
    target_sources(aether-mobile PRIVATE
        src/LiveTranslation.cpp src/LiveTranslation.h
        src/SpeechPacks.cpp src/SpeechPacks.h
        src/MobileTranslation.cpp src/MobileTranslation.h
        src/MobileEngineTranslate.cpp)
    if(OKSASDR_TRIAL)
        target_sources(aether-mobile PRIVATE src/TranslationTrial.cpp src/TranslationTrial.h)
    endif()
    target_include_directories(aether-mobile PRIVATE "${OKSASDR_SPEECH_DIR}/include")
    target_compile_definitions(aether-mobile PRIVATE OKSASDR_LIVE_TRANSLATION=1)
    # Where the languages are downloaded from (SpeechPacks.cpp): the files of a
    # release of ours made for them (mobile/tools/speech-pack-release.py, which
    # reads the address here). A trial build gives its own.
    set(OKSASDR_SPEECH_ADDRESS "https://github.com/OH6OKSA/OksaSDR/releases/download/speech-1"
        CACHE STRING "Address of the live translation's language files")
    if(NOT OKSASDR_SPEECH_ADDRESS)
        message(FATAL_ERROR "OKSASDR_LIVE_TRANSLATION: OKSASDR_SPEECH_ADDRESS is empty; no language could be downloaded")
    endif()
    set_property(SOURCE src/SpeechPacks.cpp src/MobileTranslation.cpp APPEND PROPERTY COMPILE_DEFINITIONS
        "OKSASDR_SPEECH_ADDRESS=\"${OKSASDR_SPEECH_ADDRESS}\"")
    target_link_libraries(aether-mobile PRIVATE "${OKSASDR_SPEECH_LIB}")
    # The language packs are gzip files: the same zlib the core has.
    if(USE_SYSTEM_ZLIB)
        target_link_libraries(aether-mobile PRIVATE PkgConfig::zlib)
    else()
        target_link_libraries(aether-mobile PRIVATE zlibstatic)
    endif()
    if(WIN32)
        # What the Rust runtime asks of Windows (rustc --print native-static-libs).
        target_link_libraries(aether-mobile PRIVATE ntdll userenv ws2_32 dbghelp synchronization)
    endif()
    message(STATUS "OksaSDR: live translation: yes (${_speech}), its languages from ${OKSASDR_SPEECH_ADDRESS}")
endif()

target_link_libraries(aether-mobile PRIVATE
    aethercore
    Qt6::Quick
    Qt6::QuickControls2
    # QRhi (<rhi/qrhi.h>) for the GPU 3D view.
    Qt6::GuiPrivate
)

# Precompiled shaders for Spectrum3DItem (SPIR-V, GLSL, HLSL and Metal in
# one .qsb): the desktop's resources/shaders/dss_mesh.{vert,frag}, copied
# unchanged. Regenerate after editing shaders/*.vert|frag with
#   qsb --glsl "300 es,150" --hlsl 50 --msl 12 -o X.qsb X
# so the iOS build needs no Qt ShaderTools.
# The spot alert's sound (roadmap 132): two short tones made for the app.
qt_add_resources(aether-mobile "alert_sound" PREFIX "/" BASE . FILES sounds/spot-alert.wav)
# Roadmap 423: the ready-made layouts offered beside Classic (Controls › View).
# The real look's pictures (roadmap 566, 574): own models drawn in 3D, read
# only when the look is chosen.
qt_add_resources(aether-mobile "real_look" PREFIX "/" BASE . FILES
    look/dimple.png
    look/dual.png
    look/groove.png
    look/inner.png
    look/key-down.png
    look/key-lit-down.png
    look/key-lit.png
    look/key-up.png
    look/knob.png
    look/panel.png
    look/rim-down.png
    look/rim-lit-down.png
    look/rim-lit.png
    look/rim-up.png
    look/ring-down.png
    look/ring-lit-down.png
    look/ring-lit.png
    look/ring-up.png
    look/screen.png
    look/thumb.png
    look/well.png
)
qt_add_resources(aether-mobile "layout_presets" PREFIX "/" BASE . FILES layouts/radioface.json layouts/maestro.json layouts/kx3.json layouts/kx3plain.json)
# Roadmap 433: MIDI maps the app carries for controllers it knows by name.
qt_add_resources(aether-mobile "midi_maps" PREFIX "/" BASE . FILES "midi/Hercules DJControl Starlight.xml")
# The DFNR model (roadmap 381), when ENABLE_DFNR found the library: in the
# resources at :/models/DeepFilterNet3_onnx.dfmodel, where DeepFilterFilter
# looks and unpacks it to the app's data folder. (The top level's
# DFNR_RESOURCES is generated in its own directory, out of this target's reach.)
if(ENABLE_DFNR AND AETHER_EMBED_DFNR_MODEL AND EXISTS "${DFNR_MODEL}")
    set_source_files_properties("${DFNR_MODEL}" PROPERTIES QT_RESOURCE_ALIAS "${DFNR_EMBEDDED_MODEL_NAME}")
    qt_add_resources(aether-mobile "dfnr_model" PREFIX "/models" BASE "${DEEPFILTER_DIR}/models" FILES "${DFNR_MODEL}")
endif()
qt_add_resources(aether-mobile "spectrum3d_shaders"
    PREFIX "/"
    FILES
        shaders/dss_mesh.vert.qsb
        shaders/dss_mesh.frag.qsb
)

# Symbol fonts for Android, whose own Noto Sans Symbols is a subset without
# ✎ ✕ ⌥ ⇄ and others (they drew as boxes): subsets of Noto Sans Symbols 2
# (Miscellaneous Technical, Geometric Shapes, Miscellaneous Symbols,
# Dingbats, Symbols and Arrows) and Noto Sans Math (Arrows, Mathematical
# Operators), SIL OFL 1.1 (fonts/OFL.txt). Also in the desktop build, for
# testing with AETHER_SYMBOL_FONTS=1.
if(NOT IOS AND NOT APPLE)
    qt_add_resources(aether-mobile "symbol_fonts"
        PREFIX "/"
        FILES
            fonts/NotoSansSymbols2-Subset.ttf
            fonts/NotoSansMath-Subset.ttf
    )
endif()

if(MSVC)
    # /bigobj: MobileEngine.cpp outgrows the default section count.
    target_compile_options(aether-mobile PRIVATE /W3 /Zc:__cplusplus /permissive- /utf-8 /bigobj)
    # M_PI and the other <cmath> constants the app uses.
    target_compile_definitions(aether-mobile PRIVATE _USE_MATH_DEFINES NOMINMAX)
else()
    target_compile_options(aether-mobile PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Signing identity of the iOS app. The bundle ID must be one the signing
# Apple team owns; the build number must grow with every TestFlight upload.
set(AETHER_MOBILE_BUNDLE_ID "com.aethersdr.mobile" CACHE STRING "iOS bundle identifier of aether-mobile")
set(AETHER_MOBILE_BUILD_NUMBER "1" CACHE STRING "iOS CFBundleVersion of aether-mobile")
set(AETHER_MOBILE_TEAM_ID "" CACHE STRING "Apple Developer Team ID that signs aether-mobile (empty: unsigned)")
# Android's versionCode must grow with every APK, while the number the app
# shows is the beta's there (android-beta-N shows N), so the two are apart.
set(AETHER_MOBILE_VERSION_CODE "" CACHE STRING "Android versionCode of aether-mobile (empty: the build number)")
# Roadmap 524: OksaSDR's own version, the one the stores and the app show,
# apart from the AetherSDR engine's PROJECT_VERSION (26.10.x). It starts at
# 1.0, the App Store's first version. Once Apple has approved a version, its
# number takes no more builds: raise it for the next one (1.1) then. The
# build number keeps growing on its own.
set(OKSASDR_VERSION_MAJOR 1)
set(OKSASDR_VERSION_MINOR 1)
set(OKSASDR_VERSION_PATCH 0)
set(OKSASDR_VERSION "${OKSASDR_VERSION_MAJOR}.${OKSASDR_VERSION_MINOR}")
target_compile_definitions(aether-mobile PRIVATE OKSASDR_VERSION="${OKSASDR_VERSION}")
# The build number in the app too (Log, developer link), to tell builds apart.
target_compile_definitions(aether-mobile PRIVATE AETHER_MOBILE_BUILD_NUMBER="${AETHER_MOBILE_BUILD_NUMBER}")
# The newer-version check (roadmap 111, MobileEngineUpdate.cpp): the GitHub
# APK, and the Linux AppImage the CI builds (roadmap 280: it passes
# -DAETHER_MOBILE_UPDATE_CHECK=ON; a local build stays off, its build number
# 1 would be offered every beta). TestFlight and the App Store update
# theirs; Google Play too: its copy of the same program finds it out itself
# (roadmap 548).
# The HL2 side build (side/hl2): no check. The main beta it would offer
# has no Hermes-Lite 2 discovery; the side build's users read the main
# release's notes and fetch the side release by hand.
if(FALSE)
    set(_aether_update_check_default ON)
else()
    set(_aether_update_check_default OFF)
endif()
option(AETHER_MOBILE_UPDATE_CHECK "Check GitHub for a newer beta (Android and the CI's AppImage; none in Play's copy)" ${_aether_update_check_default})
if(AETHER_MOBILE_UPDATE_CHECK)
    target_compile_definitions(aether-mobile PRIVATE AETHER_MOBILE_UPDATE_CHECK)
endif()

if(WIN32)
    # Windows 10 / 11 (roadmap 401, .github/workflows/mobile-windows.yml):
    # OksaSDR.exe, a GUI app (no console window), with its icon and version
    # (mobile/windows/OksaSDR.rc.in) and its manifest: per-monitor DPI and
    # the UTF-8 code page. The manifest goes in as a source, so CMake's own
    # mt.exe step embeds it (upstream's #3237).
    set_target_properties(aether-mobile PROPERTIES
        WIN32_EXECUTABLE TRUE)
    string(REGEX REPLACE "[^0-9]" "" OKSA_WIN_BUILD "${AETHER_MOBILE_BUILD_NUMBER}")
    if(OKSA_WIN_BUILD STREQUAL "" OR OKSA_WIN_BUILD GREATER 65535)
        set(OKSA_WIN_BUILD 0)
    endif()
    set(OKSA_WIN_ICON "${CMAKE_CURRENT_SOURCE_DIR}/windows/oksasdr.ico")
    configure_file(windows/OksaSDR.rc.in "${CMAKE_CURRENT_BINARY_DIR}/OksaSDR.rc" @ONLY)
    target_sources(aether-mobile PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/OksaSDR.rc"
        windows/OksaSDR.exe.manifest)
    # The Store package's start at the sign-in (StoreCopy.cpp).
    target_link_libraries(aether-mobile PRIVATE runtimeobject)
endif()

if(ANDROID)
    set(_aether_version_code "${AETHER_MOBILE_VERSION_CODE}")
    if(NOT _aether_version_code)
        set(_aether_version_code "${AETHER_MOBILE_BUILD_NUMBER}")
    endif()
    # The versionCode (the CI run) in the app too: the update check offers a
    # newer build of the same beta number (roadmap 133: a preview's APK and
    # the released one are both "beta N").
    target_compile_definitions(aether-mobile PRIVATE AETHER_MOBILE_ANDROID_RUN=${_aether_version_code})
    # Manifest (package fi.oh6oksa.oksasdr, permissions) and later Java glue.
    set_target_properties(aether-mobile PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_APP_NAME "OksaSDR"
        QT_ANDROID_MIN_SDK_VERSION 28
        # 36, as Google Play asks of new apps and updates since 31 Aug 2026
        # (roadmap 333). Android 16's target behaviour checked against the
        # code: predictive back is already on (enableOnBackInvokedCallback in
        # the manifest), the app locks no orientation (a tablet's lock would
        # be ignored), and edge to edge is handled (Engine.windowUnderBars).
        QT_ANDROID_TARGET_SDK_VERSION 36
        QT_ANDROID_VERSION_CODE "${_aether_version_code}"
        # As the app and the releases call it: Google Play shows this, and
        # "1.1" alone did not tell one build from the next (the user and Ian
        # Gilchrist VK1HF, 2026-12-31).
        QT_ANDROID_VERSION_NAME "${OKSASDR_VERSION} (${AETHER_MOBILE_BUILD_NUMBER})"
    )
    if(OKSASDR_TRIAL)
        set(_trial_dir "${CMAKE_CURRENT_BINARY_DIR}/android-trial")
        execute_process(COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/tools/android-trial-dir.py"
                                "${CMAKE_CURRENT_SOURCE_DIR}/android" "${_trial_dir}"
                                fi.oh6oksa.oksasdr.trial "OksaSDR Trial"
                        COMMAND_ERROR_IS_FATAL ANY)
        set_target_properties(aether-mobile PROPERTIES
            QT_ANDROID_PACKAGE_SOURCE_DIR "${_trial_dir}"
            QT_ANDROID_PACKAGE_NAME "fi.oh6oksa.oksasdr.trial"
            QT_ANDROID_APP_NAME "OksaSDR Trial")
    endif()
    # Qt loads OpenSSL at run time for TLS (SmartLink, FlexRadio release
    # checks); Android has none, so the APK carries it. Point this at a
    # checkout of https://github.com/KDAB/android_openssl (Qt's prebuilt libs).
    set(AETHER_ANDROID_OPENSSL_DIR "" CACHE PATH "KDAB android_openssl checkout (OpenSSL 3 for the APK)")
    if(AETHER_ANDROID_OPENSSL_DIR)
        set(_ssl "${AETHER_ANDROID_OPENSSL_DIR}/ssl_3/${CMAKE_ANDROID_ARCH_ABI}")
        set_property(TARGET aether-mobile APPEND PROPERTY QT_ANDROID_EXTRA_LIBS
            "${_ssl}/libcrypto_3.so" "${_ssl}/libssl_3.so")
    else()
        message(WARNING "AETHER_ANDROID_OPENSSL_DIR not set: the APK has no OpenSSL, so SmartLink cannot sign in")
    endif()
    # Vosk for logging by voice (roadmap 81): libvosk from Alphacephei's
    # vosk-android package (<dir>/<abi>/libvosk.so), opened at run time; its
    # English model goes in as assets (android/assets/vosk/en-us, put there
    # by CI, not in git). Without them the voice button is not offered.
    set(AETHER_ANDROID_VOSK_DIR "" CACHE PATH "Unpacked vosk-android package (libvosk.so per ABI)")
    if(AETHER_ANDROID_VOSK_DIR)
        set_property(TARGET aether-mobile APPEND PROPERTY QT_ANDROID_EXTRA_LIBS
            "${AETHER_ANDROID_VOSK_DIR}/${CMAKE_ANDROID_ARCH_ABI}/libvosk.so")
    else()
        message(WARNING "AETHER_ANDROID_VOSK_DIR not set: the APK has no Vosk, so voice entry is not offered")
    endif()
    # USB-C headsets: Qt 6.12.0 and 6.12.1 leave them out of their Android
    # device list (android/qt-patches). The patched class goes into the Qt
    # install's jar, which the APK packaging takes. Only for the versions
    # whose own QtAudioDeviceManager.java the patch was made from: the file
    # is the same, byte for byte, at qtmultimedia's v6.12.0 and v6.12.1.
    if(Qt6_VERSION VERSION_EQUAL 6.12.0 OR Qt6_VERSION VERSION_EQUAL 6.12.1)
        file(GLOB _android_jars "${ANDROID_SDK_ROOT}/platforms/android-*/android.jar")
        list(SORT _android_jars)
        list(POP_BACK _android_jars _android_jar)
        execute_process(COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/android/patch-qt-usb-audio.sh"
                                "${QT6_INSTALL_PREFIX}/jar" "${_android_jar}"
                        RESULT_VARIABLE _qt_usb_patch
                        OUTPUT_VARIABLE _qt_usb_patch_out
                        ERROR_VARIABLE _qt_usb_patch_out)
        if(_qt_usb_patch EQUAL 0)
            message(STATUS "Qt USB headset patch: ${_qt_usb_patch_out}")
        else()
            message(WARNING "Qt USB headset patch failed, USB-C headsets stay unused: ${_qt_usb_patch_out}")
        endif()
    else()
        message(WARNING "android/qt-patches is for Qt 6.12.0 and 6.12.1, not ${Qt6_VERSION}: USB-C headsets stay unused")
    endif()
endif()

if(IOS)
    # Audio goes through the Darwin multimedia backend; the FFmpeg plugin
    # would need FFmpeg frameworks the app neither ships nor uses.
    qt_import_plugins(aether-mobile EXCLUDE Qt6::QFFmpegMediaPlugin)
    target_sources(aether-mobile PRIVATE ios/Assets.xcassets)
    set_source_files_properties(ios/Assets.xcassets PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(aether-mobile PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER "${AETHER_MOBILE_BUNDLE_ID}"
        MACOSX_BUNDLE_BUNDLE_NAME "OksaSDR"
        MACOSX_BUNDLE_BUNDLE_VERSION "${AETHER_MOBILE_BUILD_NUMBER}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${OKSASDR_VERSION}"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist.in"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${AETHER_MOBILE_BUNDLE_ID}"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
        XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon"
        XCODE_ATTRIBUTE_CURRENT_PROJECT_VERSION "${AETHER_MOBILE_BUILD_NUMBER}"
        XCODE_ATTRIBUTE_MARKETING_VERSION "${OKSASDR_VERSION}"
        # Multicast Networking, for finding a radio by its discovery
        # broadcasts (roadmap 165). The CI archives unsigned and signs the
        # archived app with this file before the export
        # (mobile/tools/ios-entitlements.sh); a signed Xcode build reads it
        # from here.
        XCODE_ATTRIBUTE_CODE_SIGN_ENTITLEMENTS "${CMAKE_CURRENT_SOURCE_DIR}/ios/OksaSDR.entitlements"
    )
    if(AETHER_MOBILE_TEAM_ID)
        set_target_properties(aether-mobile PROPERTIES
            XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${AETHER_MOBILE_TEAM_ID}"
            XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
        )
    endif()
endif()
