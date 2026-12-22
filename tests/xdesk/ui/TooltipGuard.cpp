/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 15/12/2026 by @author Tsukini

File Name:
##  @file TooltipGuard.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/ui/gui/TooltipGuard.hpp"
#include <gtest/gtest.h>
#include <QElapsedTimer>
#include <QApplication>
#include <QHelpEvent>
#include <functional>
#include <QToolTip>
#include <QCursor>
#include <memory>

// Events processed until the condition is true or the time is over
static bool wait_for(const int ms, const std::function<bool(void)>& done)
{
    QElapsedTimer timer;

    timer.start();
    while (!done() && !timer.hasExpired(ms))
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    return done();
}

// A window with a tooltip shown under the pointer, closed by each event in turn
class TooltipGuard: public ::testing::Test {
    protected:
        std::unique_ptr<QApplication> _app;
        std::unique_ptr<QWidget> _window;

        void SetUp(void) override
        {
            static int argc = 1;
            static char name[] = "unit_tests";
            static char* argv[] = {name, nullptr};

            if (QCoreApplication::instance()) GTEST_SKIP() << "an application already runs";
            qputenv("QT_QPA_PLATFORM", "offscreen");
            this->_app = std::make_unique<QApplication>(argc, argv);
            this->_app->installEventFilter(new xdesk::ui::gui::TooltipGuard(this->_app.get()));
            this->_window = std::make_unique<QWidget>();
            this->_window->setGeometry(100, 100, 200, 200);
            this->_window->setToolTip("tip");
            this->_window->show();
            QCursor::setPos(200, 200);
            (void)wait_for(50, []() {return false;});
            QHelpEvent help(QEvent::ToolTip, {100, 100}, {200, 200});
            QApplication::sendEvent(this->_window.get(), &help);
            ASSERT_TRUE(QToolTip::isVisible());
        };
        void TearDown(void) override
        {
            this->_window.reset();
            this->_app.reset();
        };

        // hideText() waits a moment before closing
        bool closed(void) const {return wait_for(1500, []() {return !QToolTip::isVisible();});};
};

TEST_F(TooltipGuard, StaysWhileHovered)
{
    (void)wait_for(700, []() {return false;});
    EXPECT_TRUE(QToolTip::isVisible());
}

TEST_F(TooltipGuard, ClosedWhenThePointerIsElsewhere)
{
    QCursor::setPos(700, 500); // no leave event needed
    EXPECT_TRUE(this->closed());
}

TEST_F(TooltipGuard, ClosedWhenTheWindowMoves)
{
    this->_window->move(120, 110);
    EXPECT_TRUE(this->closed());
}

TEST_F(TooltipGuard, ClosedWhenTheWindowIsHidden)
{
    this->_window->hide();
    EXPECT_TRUE(this->closed());
}

TEST_F(TooltipGuard, ClosedWhenTheFocusIsLost)
{
    QEvent event(QEvent::WindowDeactivate);

    QApplication::sendEvent(this->_window.get(), &event);
    EXPECT_TRUE(this->closed());
}
