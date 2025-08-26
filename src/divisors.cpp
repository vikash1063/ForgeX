#include<bits/stdc++.h>
using namespace std;

int divisors(int n1)
{
    int div=0;
    for(int i=1; i<=sqrt(n1); i++)
    {
        if(n1%i==0)
        {
            div++;
            if((n1/i)!=i)
            div++;
        }
    }
    return div;
}
