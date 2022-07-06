#ifndef TEST_H
#define TEST_H

#include <iostream>
#include <string>
#include "gtest/gtest.h"
#include "testdef.h"
#include "testdata.h"
#include "imageutils.h"
#include "imagehander.h"


// The fixture for testing class Foo.
class TestBase : public ::testing::Test {
public:
    TestBase():m_skip(""){

    };
    ~TestBase(){
        if (not m_skip.empty()) {
            EXPECT_FALSE(HasFailure())
                << "skip message is set, but something failed";
            if (not HasFailure()) {
                RecordProperty("skipped", true);
                std::cout << "[ SKIPPED ] " << m_skip << std::endl;
            }
            }
    };

    void skipTest(const std::string& message)
    {
        ASSERT_FALSE(message.empty())
            << "test logic error: skip message cannot be empty";
        ASSERT_TRUE(m_skip.empty())
            << "test logic error: test already marked as skipped";
        m_skip = message;
    };
    virtual void skipTest(){};

    virtual bool checkParams(){return true;};
    virtual bool excute(){return true;};

protected:
    // You can remove any or all of the following functions if its body
    // is empty.

    // If the constructor and destructor are not enough for setting up
    // and cleaning up each test, you can define the following methods:

    virtual void SetUp()
    {
    // Code here will be called immediately after the constructor (right
    // before each test).
    }

    virtual void TearDown()
    {
    // Code here will be called immediately after each test (right
    // before the destructor).
    }

    // Objects declared here can be used by all tests in the test case for
    // VAAPIFixture.
    std::string m_skip;
};


#endif // TEST_H
