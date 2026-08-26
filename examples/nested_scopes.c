// Deeply nested scopes to stress scope stack and cache
int global_val = 1;

int deep_nesting(void) {
    int l1 = 10;
    {
        int l2 = 20;
        {
            int l3 = 30;
            {
                int l4 = 40;
                {
                    int l5 = 50;
                    {
                        int l6 = 60;
                        {
                            int l7 = 70;
                            {
                                int l8 = 80;
                                int total = global_val + l1 + l2 + l3 + l4 + l5 + l6 + l7 + l8;
                                return total;
                            }
                        }
                    }
                }
            }
        }
    }
}
