## Goal

- Take a NP Hard problem and formulate it as a SAT problem
- Two parts

## Part 1

## Logs

A Correct Deterministic Algorithm for J=0:

    Check Possibility: For each metro line k, check if its start s_k(x, y) and end e_k(x, y) have either the same x-coordinate or the same y-coordinate.

        If even one line fails this check, no straight-line path is possible. The problem is UNSAT. No need to proceed.

    Check Intersection: If all lines can be straight:

        For each pair of lines (k1, k2):

            Calculate the set of grid cells occupied by the straight path of k1.

            Calculate the set of grid cells for k2.

            Check if these two sets of cells have any intersection.

        If you find even one pair of lines that intersect, the problem is UNSAT.

    Conclusion: If you pass both checks, the problem is SAT, and the solution is the set of all straight-line paths.

You would implement this logic directly and, if it passes, print the metromap. If it fails, print "0". No MiniSat call is needed.

Refinement for J=1

Your intuition is spot-on, but your complexity concern of 2^K can be easily avoided by letting the SAT solver do the work. This is the perfect use case for your new strategy.

Refined SAT Strategy for J=1:

    Pre-computation & Path Generation:

        For each metro line k:

            If s_k and e_k share an axis, it has only one possible path (a J=0 straight line). This path is fixed.

            If they do not share an axis, there are exactly two possible one-turn paths (L-shapes).

                Path A: Move horizontally first, then vertically.

                Path B: Move vertically first, then horizontally.

        For each potential path, calculate and store the set of grid cells it occupies.

    Boolean Variables:

        For each line k that has two path options (A and B), create one boolean variable, P_k.

        Let P_k = true mean "line k uses Path A".

        Let P_k = false (or ¬P_k) mean "line k uses Path B".

        (Lines with only one fixed path don't need a variable).

    CNF Clauses (The Non-Intersection Constraint):

        Iterate through every pair of lines (k1, k2).

        Check for intersections between their possible paths. This generates your clauses:

            Case 1: k1 (fixed) and k2 (choice): If the fixed path of k1 intersects with Path A of k2, you add a unit clause: (¬P_k2). This forces k2 to take Path B.

            Case 2: k1 (choice) and k2 (choice):

                If Path A of k1 intersects with Path A of k2, add clause: (¬P_k1 ∨ ¬P_k2).

                If Path A of k1 intersects with Path B of k2, add clause: (¬P_k1 ∨ P_k2).

                If Path B of k1 intersects with Path A of k2, add clause: (P_k1 ∨ ¬P_k2).

                If Path B of k1 intersects with Path B of k2, add clause: (P_k1 ∨ P_k2).

This creates a clean, efficient SAT problem with at most K variables and a polynomial number of clauses (O(K²)) that MiniSat can solve very quickly.

Strategy for J=2

We extend the same logic. The main challenge is the increased number of possible paths.

    Pre-computation: For each line k, generate all possible paths with 0, 1, or 2 turns. A 2-turn path is typically a C-shape or Z-shape. The number of these paths is manageable, roughly 2 * (N + M) for each line.

    Boolean Variables (One-Hot Encoding):

        For a line k with NumPaths_k possible paths, create NumPaths_k boolean variables: P_{k,1}, P_{k,2}, ..., P_{k,NumPaths_k}.

        P_{k,i} = true means "line k takes its i-th possible path".

    CNF Clauses:

        Constraint 1: Each line must take exactly one path. For each line k:

            "At least one": (P_{k,1} ∨ P_{k,2} ∨ ...)

            "At most one": For every pair of paths (i, j) for line k, add the clause (¬P_{k,i} ∨ ¬P_{k,j}).

        Constraint 2: No two chosen paths may intersect. For every pair of lines (k1, k2):

            For every path i of line k1 and every path j of line k2:

                Pre-compute if Path(k1, i) intersects with Path(k2, j).

                If they intersect, add the clause: (¬P_{k1,i} ∨ ¬P_{k2,j}).

Strategy for J=3

This is where your high-level strategy starts to become computationally expensive, not for the SAT solver, but for your own pre-computation step.

    The Problem: The number of possible 3-turn paths for a single metro line explodes. It's a large polynomial function of N and M. Generating all of them, storing their cell sets, and then performing O(K² * NumPaths²)  intersection checks to generate clauses can become slower than just letting the original segment-based solver run.

    Recommendation: While you could apply the same one-hot encoding logic from J=2, you will find that your run1.sh script becomes very slow. For J=3, the initial, more general encoding (building paths from segments) is likely more practical and scalable. It has more variables for the SAT solver to handle, but it saves you from the massive pre-computation bottleneck.

In summary, your new strategy is excellent for J=0 and J=1, and feasible for J=2. For J=3, you should consider reverting to the more general segment-based encoding to avoid the pre-computation bottleneck.