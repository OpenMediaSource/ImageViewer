#ifndef TEST_H
#define TEST_H

#include <iostream>
#include <string>
#include "gtest/gtest.h"
#include "testdef.h"
#include "testdata.h"


// The fixture for testing class Foo.
class TestBase : public ::testing::Test {
public:
    TestBase();

    virtual ~TestBase();

    void doTerminate();

    void skipTest(const std::string& message);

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
};


#endif // TEST_H
