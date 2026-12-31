#include "kick_ui/recent_project/kick_RecentProject_Utils.h"
namespace ui
{
    /////////////////////////////////////////////////////////////////
    ////////   LoadProjectAndAnimation   ////////////////////////////
    /////////////////////////////////////////////////////////////////

    LoadProjectAndAnimation::LoadProjectAndAnimation()
        : juce::Thread( "LoadProject" )
    {
        ae.addListener( this );
    }

    LoadProjectAndAnimation::~LoadProjectAndAnimation()
    {
        ae.removeListener( this );
    }

    void LoadProjectAndAnimation::startLoading( juce::File project )
    {
        // A second tap can arrive before the animation covers the screen. Starting twice would leave one of two popups open forever.
        if( ui::RecentProject::isProjectLoading )
            return;

        ui::RecentProject::isProjectLoading = true;
        proj                                = project;
        // Start the animation first: onProjectLoaded() only stops an animation that is already running.
        startAnimation();
        startThread();
    }

    void LoadProjectAndAnimation::onProjectLoaded( juce::File file )
    {
        if( isAnimationRunning() )
        {
            juce::Timer::callAfterDelay( 200, [this]() {
                //No need to free the LoadAnimation object, once LoadProjectAndAnimation static object destroyed then it will automatically destroy LoadAnimation object
                stopAnimation();
                kick_ui::signals::sigScreenOpen( kick_ui::Screen::HomeListView );
                ui::RecentProject::isProjectLoading = false;
            } );
        }
    }

    void LoadProjectAndAnimation::run()
    {
        mt::getAudioInterface().loadProject( proj );
    }
}
