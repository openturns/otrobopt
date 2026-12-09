%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment
R"RAW(Monte-Carlo intersite-proj-th sequential space-filling design.

Implements the *mc-intersite-proj-th* from K. Crombecq, "Surrogate modelling
of noisy high-dimensional data", PhD thesis, Ghent University, 2011,
Chapter 2, Section 2.5.4.2, p. 58.

The object holds the current design as its state. Calling *generate(n)*
selects *n* new points one by one from the current design and returns
only the new points, without modifying the state. Call *add* to append
points (generated or external) to the current design.

At each iteration :math:`k \cdot n` uniform candidates are drawn in the
domain (:math:`k` = *candidateNumberFactor*, :math:`n` = current design
size). A candidate :math:`p` is scored against the current design
:math:`P` by:

.. math::

    \mathrm{intersite-proj-th}(P, p) =
      \begin{cases}
        0 & \text{if } \min_{p_i \in P} \|p_i - p\|_{-\infty} < d_{\min} \\
        \min_{p_i \in P} \|p_i - p\|_2 & \text{otherwise}
      \end{cases}

with the projected-distance threshold :math:`d_{\min} = 2 \alpha / n`
in the reference :math:`[-1, 1]^d` cube. For a general bounded domain
with side lengths :math:`L_k`, per-dimension thresholds
:math:`d_{\min}^k = \alpha L_k / n` are used. Default :math:`\alpha=0.5`.

Candidates passing the threshold are ranked by intersite distance and
the one maximizing :math:`\min_{p_i \in P} \|p_i - p\|_2` is selected. If
no candidate passes the threshold, the equation scores every candidate
zero: the candidate maximizing the normalized projected distance
:math:`\min_{p_i, k} |p_k - p_{i,k}| / L_k` is then selected instead,
breaking ties by intersite distance. For example, with domain [0, 1],
initial design [0.5] and :math:`\alpha=1`, every candidate fails the
threshold and the fallback picks the candidate furthest from 0.5 in
projected distance.

Parameters
----------
inputSample : :py:class:`openturns.Sample`
    Initial design :math:`P`. Points must lie inside *domain*.
    May be empty, in which case the first new point is drawn uniformly
    in the domain.
domain : :py:class:`openturns.Domain`
    Allowed region for new points. Only :py:class:`openturns.Interval`,
    :py:class:`openturns.MeshDomain` and :py:class:`openturns.LevelSet`
    are supported. Must be bounded (finite bounds) with strictly positive
    side lengths, i.e. upperBound > lowerBound component-wise
    (non-degenerate volume, not just non-empty).

Examples
--------
>>> import openturns as ot
>>> import otrobopt
>>> domain = ot.Interval([0.0, 0.0], [1.0, 1.0])
>>> x0 = ot.Sample([[0.5, 0.5]])
>>> exp = otrobopt.MCIntersiteProjThExperiment(x0, domain)
>>> newPoints = exp.generate(5)
>>> exp.add(newPoints)
>>> fullDesign = exp.getInputSample()
)RAW"

// ---------------------------------------------------------------------

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::generate
"Generate new points from the current design.

Does not modify the state: call *add* to append the returned points.

Parameters
----------
size : int
    Number of new points.

Returns
-------
newPoints : :py:class:`openturns.Sample`
    The newly selected points."

// ---------------------------------------------------------------------

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::add
"Append points to the current design.

Parameters
----------
sample : :py:class:`openturns.Sample`
    Points to append, must lie inside the domain."

// ---------------------------------------------------------------------

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::getInputSample
"Current design accessor.

Returns
-------
inputSample : :py:class:`openturns.Sample`
    Current design points (enlarged by *add*)."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::setInputSample
"Current design accessor.

Parameters
----------
inputSample : :py:class:`openturns.Sample`
    Initial design points, must lie inside the domain."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::getDomain
"Domain accessor.

Returns
-------
domain : :py:class:`openturns.Domain`
    Allowed region for new points."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::setDomain
"Domain accessor.

Parameters
----------
domain : :py:class:`openturns.Domain`
    Allowed region (:py:class:`openturns.Interval`, :py:class:`openturns.MeshDomain` or :py:class:`openturns.LevelSet`)."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::getDistribution
"Candidate distribution accessor.

Returns
-------
distribution : :py:class:`openturns.Distribution`
    Uniform over the mesh for a :py:class:`openturns.MeshDomain`,
    uniform over the domain bounding box otherwise, by default."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::setDistribution
"Candidate distribution accessor.

Parameters
----------
distribution : :py:class:`openturns.Distribution`
    Custom candidate distribution, rejected outside the domain."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::getAlpha
"Alpha accessor.

Returns
-------
alpha : float
    Projected-distance threshold tolerance."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::setAlpha
"Alpha accessor.

Parameters
----------
alpha : float
    Non-negative threshold tolerance."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::getCandidateNumberFactor
"Candidate number factor accessor.

Returns
-------
factor : int
    Candidates per existing point at each iteration."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::setCandidateNumberFactor
"Candidate number factor accessor.

Parameters
----------
factor : int
    Positive number of candidates per existing point."

%feature("docstring") OTROBOPT::MCIntersiteProjThExperiment::getGenerationIndices
"Generation indices accessor.

Returns
-------
indices : :py:class:`openturns.Indices`
    End index of each generation."
