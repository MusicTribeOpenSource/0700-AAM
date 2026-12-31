#pragma once
#include <kick_ui/modes/filebrowser/kick_fileUtils.h>
#include <algorithm>
#include <map>
namespace ui
{
    namespace fileUtils
    {
        int lastPressedPad = -1;

        juce::String getSdCardMountedPath()
        {
            return "/mnt//sdcard";
        }
        juce::String getUsbMountedPath()
        {
            return "/mnt//flash";
        }

        bool getSdCardStatus()
        {
#if defined( LINUX ) || defined( __linux__ )
            const char* sdCardDevicePath = "/dev/mmcblk1";
            if( access( sdCardDevicePath, F_OK ) != -1 )
                return true;
            else
                return false;
#endif
            return false;
        }

        bool getUsbStatus()
        {
#if defined( LINUX ) || defined( __linux__ )
            const char* usbDevicePath = "/dev/sda";
            if( access( usbDevicePath, F_OK ) != -1 )
                return true;
            else
                return false;
#endif
            return false;
        }

        juce::int32 calculateFolderSize( juce::File filePath )
        {
            juce::int64 totalSize = 0;

            if( filePath.isDirectory() )
            {
                juce::Array<juce::File> files;
                filePath.findChildFiles( files, juce::File::findFilesAndDirectories, true );

                for( const auto& file : files )
                {
                    if( file.isDirectory() )
                        calculateFolderSize( file );
                    else
                        totalSize += file.getSize();
                }
            }
            else
                totalSize = filePath.getSize();
            return totalSize;
        }
        void setSdCardEjectStatus( bool status )
        {
            isSdCardEject = status;
        }
        void setUsbEjectStatus( bool status )
        {
            isUSBEject = status;
        }
        bool getSdCardEjectStatus()
        {
            return isSdCardEject;
        }
        bool getUsbEjectStatus()
        {
            return isUSBEject;
        }

        juce::String getFilePath( juce::String originalFullPath, juce::String replacementPath )
        {
            juce::String searchLabel = getDefaultPath().getFullPathName();
            int          pos         = originalFullPath.indexOf( searchLabel );
            if( pos != -1 )
                originalFullPath = originalFullPath.replaceSection( pos, searchLabel.length(), replacementPath );
            return originalFullPath;
        }

        bool hasSampleAssignedToPad( int LastPressedPad )
        {
            auto&                       ae = mt::getAudioInterface();
            std::vector<mt::MTISample*> samples;

            ae.getProgramSamples( ae.getSelectedProgram(), samples );
            for( auto& sample : samples )
            {
                if( ae.getSelectedProgramData()->type == mt::MTProgramType::Keygroup )
                    return kick_ui::Pad_Assigned;
                auto index = (int)sample->keyNote.get() - ae.getBankOffset();
                if( juce::isPositiveAndBelow( index, 16 ) && sample->getSource( 0 ).length() )
                    if( index == LastPressedPad )
                        return kick_ui::Pad_Assigned;
            }
            return kick_ui::Pad_NotAssigned;
        }

        void setHighlightLED( int hwPadIndex )
        {
            if( juce::isPositiveAndBelow( hwPadIndex, _NUM_PADS_IN_COMPONENT ) )
            {
                if( ui::fileUtils::lastPressedPad < 0 )
                {
                    ui::fileUtils::lastPressedPad = hwPadIndex;
                    contracts::DclSignals::sendCommandToDcl( contracts::DclContractsHelper::
                                                                 setPadDataMessage( lastPressedPad,
                                                                                    contracts::DeviceControlContracts::PadButtonState::StateOn,
                                                                                    contracts::DeviceControlContracts::padColourlightGreen1 ) );
                }
                if( ui::fileUtils::lastPressedPad != hwPadIndex )
                {
                    if( hasSampleAssignedToPad( ui::fileUtils::lastPressedPad ) == kick_ui::Pad_Assigned )
                        contracts::DclSignals::sendCommandToDcl( contracts::DclContractsHelper::
                                                                     setPadDataMessage( lastPressedPad,
                                                                                        contracts::DeviceControlContracts::PadButtonState::StateOn,
                                                                                        contracts::DeviceControlContracts::padColourDarkYellow ) );
                    else
                        contracts::DclSignals::sendCommandToDcl( contracts::DclContractsHelper::
                                                                     setPadDataMessage( lastPressedPad,
                                                                                        contracts::DeviceControlContracts::PadButtonState::StateOn,
                                                                                        contracts::DeviceControlContracts::PadColourTrans ) );
                    contracts::DclSignals::sendCommandToDcl( contracts::DclContractsHelper::
                                                                 setPadDataMessage( hwPadIndex,
                                                                                    contracts::DeviceControlContracts::PadButtonState::StateOn,
                                                                                    contracts::DeviceControlContracts::padColourlightGreen1 ) );
                    ui::fileUtils::lastPressedPad = hwPadIndex;
                }
            }
        }
    }

    /////////////////////////////////////////////////////////////////
    ////////   LoadSamplesAndAnimation   ////////////////////////////
    /////////////////////////////////////////////////////////////////

    LoadSamplesAndAnimation::LoadSamplesAndAnimation()
        : juce::Thread( "LoadSample" )
    {
    }

    LoadSamplesAndAnimation::~LoadSamplesAndAnimation()
    {
    }

    void LoadSamplesAndAnimation::startLoading( const juce::Array<juce::File>& assetsFiles, std::function<void()> onCompleteCallback )
    {
        sampleLoaded       = false;
        completionCallback = std::move( onCompleteCallback );
        assetsFile         = assetsFiles;
        startThread();
        startAnimation();
    }

    void LoadSamplesAndAnimation::ensureProgram()
    {
        auto& ae = mt::getAudioInterface();
        if( ae.getSelectedProgramData() )
            return;

        if( !ae.getNumSequences() )
            ae.createSequence();
        const auto sequence = ae.getSelectedSequence();
        if( !ae.getNumTracks( sequence ) )
            ae.createTrack( sequence );

        const auto program = ae.createProgram( mt::MTProgramType::Drum );
        ae.setSelectedProgram( program );
        if( !ae.getProgramForTrack( sequence, ae.getSelectedTrack() ) )
            ae.setProgramToTrack( program, sequence, ae.getSelectedTrack() );
    }

    void LoadSamplesAndAnimation::assignToPads( const juce::Array<juce::File>& Files )
    {
        auto&      ae         = mt::getAudioInterface();
        const auto program    = ae.getSelectedProgram();
        const auto bankOffset = ae.getBankOffset();
        const auto type       = ae.getProgramType( program );

        if( type != mt::MTProgramType::Drum && type != mt::MTProgramType::Clip )
        {
            // One sample covers all keys here, so only the first file can be used.
            ae.addSampleToProgram( program, juce::jmax( 0, ui::fileUtils::lastPressedPad ) + bankOffset, Files.getFirst().getFullPathName() );
            return;
        }

        std::map<int, juce::String> used;
        std::vector<mt::MTISample*> samples;
        ae.getProgramSamples( program, samples );
        for( const auto* sample : samples )
            if( sample && sample->layers[0]->source.get().isNotEmpty() )
                used[sample->keyNote.get()] = sample->layers[0]->source.get();

        // Start at the pad the user pressed last, or else at the first pad of the bank. Never replace the sample of a pad that is in use.
        auto pad = juce::jmax( 0, ui::fileUtils::lastPressedPad ) + bankOffset;
        for( const auto& file : Files )
        {
            const auto path = file.getFullPathName();
            if( std::any_of( used.begin(), used.end(), [&]( const auto& it ) { return it.second == path; } ) )
                continue;
            while( pad < MIDI::MAX && used.count( pad ) )
                ++pad;
            if( pad > MIDI::MAX || used.count( pad ) )
                break;
            ae.addSampleToProgram( program, pad, path );
            used[pad] = path;
        }
    }

    void LoadSamplesAndAnimation::run()
    {
        juce::Array<juce::File> loaded;
        for( const auto& file : assetsFile )
            if( file.hasFileExtension( sampleFileList ) )
            {
                const auto result = mt::getAudioInterface().addAsset( file.getFullPathName(), mt::AssetTypes::Samples );
                if( result == mt::AssetAdded || result == mt::AssetAlreadyExists )
                    loaded.add( file );
            }

        juce::MessageManager::callAsync( [this, loaded]() {
            if( loaded.isEmpty() )
            {
                auto p = new FilePopup( assetsFile.isEmpty() ? "Please Select the sample to load" : "Selected file cannot be loaded", false, false );
                mt::utils::showDialog(
                    "WARNING!", p, [p]( int ) { delete p; }, { 0, 0, 600, 360 }, Theme::backgroundColour( 1 ), Theme::titleColour( 1 ), Theme::backgroundColour( 2 ) );
            }
            else
            {
                ensureProgram();
                assignToPads( loaded );
                sampleLoaded = true;
            }
            if( completionCallback )
                completionCallback();
        } );
    }

}
